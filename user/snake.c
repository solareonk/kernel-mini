#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dialog.h"
#include "lib.h"
#include "screen.h"
#include "text.h"

/*
 * Characters are twice as tall as they are wide, so two of them next to each
 * other make a square. The board has a wall around it that is one square thick.
 */
#define WIDTH      38
#define HEIGHT     20
#define SQUARES    (WIDTH * HEIGHT)
#define TOP_WALL   1    /* its row on the screen */
#define FIRST_ROW  (TOP_WALL + 1)

#define COLOR_WALL 0x08
#define COLOR_BODY 0x02
#define COLOR_HEAD 0x0A
#define COLOR_FOOD 0x0C

/* How squares are drawn. 0xDB is a character that fills its whole cell. */
#define FULL_SQUARE "\xDB\xDB"
#define FOOD_SQUARE "()"

#define START_ROW    10
#define START_COLUMN 8      /* where the tail is */
#define START_LENGTH 4

#define POINTS       10
#define MOST_POINTS  ((SQUARES - START_LENGTH) * POINTS)

/* Milliseconds for one step. Every bite makes the snake a little faster. */
#define SLOWEST   130
#define FASTEST   60
#define FASTER_BY 2

#define BEST_FILE "snake.best"

/* In the same order as the keys. The opposite of each is one bit away. */
enum direction { UP, DOWN, LEFT, RIGHT };

enum square { EMPTY, SNAKE, FOOD };

enum result { GOES_ON, GAME_OVER, WON, QUIT };

static uint8_t board[SQUARES];

/* Where each part of the snake is. This goes around: 0 comes after the end. */
static int body[SQUARES];
static int head;
static int length;

static enum direction direction;

/*
 * Turns that are still to come, one for each step. Without this, the first of
 * two quick turns would get lost.
 */
#define MOST_TURNS 2

static enum direction turns[MOST_TURNS];
static int            turn_count;

static int score;
static int best;

/* A simple way to get numbers that look random, called xorshift. */
static uint32_t random_state;

static int pick(int count)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return (int)(random_state % (uint32_t)count);
}

/* Call this only if there is an empty square. */
static void place_food(void)
{
    int skip = pick(SQUARES - length);
    int at   = 0;

    while (board[at] != EMPTY || skip-- > 0)
        at++;
    board[at] = FOOD;
}

static void start_game(void)
{
    memset(board, EMPTY, sizeof(board));
    for (int i = 0; i < START_LENGTH; i++) {
        body[i]        = START_ROW * WIDTH + START_COLUMN + i;
        board[body[i]] = SNAKE;
    }
    head       = START_LENGTH - 1;
    length     = START_LENGTH;
    direction  = RIGHT;
    turn_count = 0;
    score      = 0;

    /* Nobody starts at exactly the same moment twice. It can't be 0. */
    random_state = uptime() | 1;
    place_food();
}

static void turn(enum direction to)
{
    enum direction last = turn_count > 0 ? turns[turn_count - 1] : direction;

    if (to != last && to != (last ^ 1) && turn_count < MOST_TURNS)
        turns[turn_count++] = to;
}

/* Returns the square that the snake goes to next, or -1 if that's the wall. */
static int next_square(void)
{
    static const int down[]  = { [UP] = -1, [DOWN] = 1, [RIGHT] = 0 };
    static const int right[] = { [LEFT] = -1, [RIGHT] = 1 };

    int row    = body[head] / WIDTH + down[direction];
    int column = body[head] % WIDTH + right[direction];

    if (row < 0 || row >= HEIGHT || column < 0 || column >= WIDTH)
        return -1;
    return row * WIDTH + column;
}

static enum result step(void)
{
    if (turn_count > 0) {
        direction = turns[0];
        turn_count--;
        memmove(turns, turns + 1, (size_t)turn_count * sizeof(turns[0]));
    }

    int to   = next_square();
    int tail = body[(head + SQUARES - (length - 1)) % SQUARES];

    /* The end of the tail is fine, because that moves away right now. */
    if (to < 0 || (board[to] == SNAKE && to != tail))
        return GAME_OVER;

    bool eats = board[to] == FOOD;

    if (!eats) {
        board[tail] = EMPTY;
        length--;
    }
    head       = (head + 1) % SQUARES;
    body[head] = to;
    board[to]  = SNAKE;
    length++;

    if (eats) {
        score += POINTS;
        if (length == SQUARES)
            return WON;
        place_food();
    }
    return GOES_ON;
}

static void draw_square(int row, int column, uint8_t color, const char *text)
{
    screen_text(row, column, 2, color, text);
}

/* Draws everything, with these keys in the bottom row. */
static void draw(const char *keys)
{
    char points[SCREEN_WIDTH] = "";

    append(points, sizeof(points), "Score ");
    append_number(points, sizeof(points), (size_t)score);
    append(points, sizeof(points), "   Best ");
    append_number(points, sizeof(points),
                  (size_t)(score > best ? score : best));

    screen_clear();
    screen_bar(0, " Snake", points);
    screen_text(DIALOG_ROW, 0, SCREEN_WIDTH, COLOR_BAR, keys);

    for (int column = 0; column < SCREEN_WIDTH; column += 2) {
        draw_square(TOP_WALL, column, COLOR_WALL, FULL_SQUARE);
        draw_square(FIRST_ROW + HEIGHT, column, COLOR_WALL, FULL_SQUARE);
    }
    for (int row = FIRST_ROW; row < FIRST_ROW + HEIGHT; row++) {
        draw_square(row, 0, COLOR_WALL, FULL_SQUARE);
        draw_square(row, SCREEN_WIDTH - 2, COLOR_WALL, FULL_SQUARE);
    }

    for (int i = 0; i < SQUARES; i++) {
        int row    = FIRST_ROW + i / WIDTH;
        int column = 2 + i % WIDTH * 2;

        if (board[i] == FOOD)
            draw_square(row, column, COLOR_FOOD, FOOD_SQUARE);
        else if (board[i] == SNAKE)
            draw_square(row, column, i == body[head] ? COLOR_HEAD : COLOR_BODY,
                        FULL_SQUARE);
    }
}

#define PANEL_ROW    4
#define PANEL_COLUMN 16
#define PANEL_WIDTH  48

static void draw_centered(int row, const char *text)
{
    int margin = (PANEL_WIDTH - (int)strlen(text)) / 2;

    screen_text(row, PANEL_COLUMN, PANEL_WIDTH, COLOR_MARKED, "");
    screen_text(row, PANEL_COLUMN + margin, PANEL_WIDTH - margin, COLOR_MARKED,
                text);
}

/* Shows a few words on top of the board, above where the snake starts. */
static void show_panel(const char *keys, const char *title, const char *text,
                       const char *more)
{
    draw(keys);
    draw_centered(PANEL_ROW, "");
    draw_centered(PANEL_ROW + 1, title);
    draw_centered(PANEL_ROW + 2, "");
    draw_centered(PANEL_ROW + 3, text);
    draw_centered(PANEL_ROW + 4, more);
    draw_centered(PANEL_ROW + 5, "");
    dialog_show(-1, -1);
}

static bool is_quit(int key)
{
    return key == 'q' || key == 'Q' || key == KEY_CONTROL('c');
}

/* Waits for one of these two. Returns false if it's the one that quits. */
static bool wait_for(char wanted)
{
    for (;;) {
        int key = read_key();

        if (is_quit(key))
            return false;
        if (key < KEY_UP && to_lower((char)key) == wanted)
            return true;
    }
}

static void show_game(void)
{
    draw(" Arrows Turn   P Pause   Q Quit");
    dialog_show(-1, -1);
}

/* Returns false to quit. */
static bool pause(void)
{
    /* On the wall, because a panel could be in front of the snake. */
    draw(" P Go on   Q Quit");
    screen_text(TOP_WALL, 36, 8, COLOR_MARKED, " Paused ");
    dialog_show(-1, -1);
    return wait_for('p');
}

static uint32_t step_time(void)
{
    int time = SLOWEST - score / POINTS * FASTER_BY;

    return (uint32_t)(time > FASTEST ? time : FASTEST);
}

/* Handles keys until it's time for the next step. Returns false to quit. */
static bool wait_for_step(void)
{
    uint32_t end = uptime() + step_time();

    for (;;) {
        /* Subtracting first keeps this right when the uptime wraps. */
        int32_t left = (int32_t)(end - uptime());

        if (left <= 0)
            return true;

        int key = wait_key((uint32_t)left);

        if (is_quit(key))
            return false;
        if (key >= KEY_UP && key <= KEY_RIGHT)
            turn((enum direction)(key - KEY_UP));
        if (key == 'p' || key == 'P') {
            if (!pause())
                return false;
            show_game();
            end = uptime() + step_time();
        }
    }
}

static enum result play(void)
{
    enum result result = GOES_ON;

    start_game();
    while (result == GOES_ON) {
        show_game();
        result = wait_for_step() ? step() : QUIT;
    }
    return result;
}

/* Returns 0 if there is no best score yet, or if it makes no sense. */
static int load_best(void)
{
    char text[16];
    int  size   = read_file(BEST_FILE, text, sizeof(text));
    int  number = 0;

    if (size > (int)sizeof(text))
        return 0;
    if (size > 0 && text[size - 1] == '\n')
        size--;
    for (int i = 0; i < size; i++) {
        if (text[i] < '0' || text[i] > '9')
            return 0;
        number = number * 10 + (text[i] - '0');
        if (number > MOST_POINTS)
            return 0;
    }
    return number;
}

static bool save_best(void)
{
    char text[16] = "";

    append_number(text, sizeof(text), (size_t)best);
    append(text, sizeof(text), "\n");
    return write_file(BEST_FILE, text, strlen(text)) == 0;
}

#define NOT_SAVED "Your best score couldn't be saved."

int main(const char *arguments)
{
    (void)arguments;

    best = load_best();
    start_game();
    show_panel(" Enter Start   Q Quit", "Snake",
               "Eat, grow, and don't bump into anything.", "");

    while (wait_for('\n')) {
        enum result result   = play();
        bool        is_best  = score > best;
        bool        is_saved = true;

        if (is_best) {
            best     = score;
            is_saved = save_best();
        }
        if (result == QUIT) {
            if (!is_saved)
                print(NOT_SAVED "\n");
            return is_saved ? 0 : 1;
        }

        char points[PANEL_WIDTH] = "You got ";

        append_number(points, sizeof(points), (size_t)score);
        append(points, sizeof(points), " points.");
        show_panel(" Enter Play again   Q Quit",
                   result == WON ? "You win! The board is full." : "Game over",
                   points,
                   !is_saved ? NOT_SAVED
                   : is_best ? "That's your best score so far!" : "");
    }
    return 0;
}
