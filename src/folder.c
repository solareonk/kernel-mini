#include "folder.h"

#include "disk.h"
#include "string.h"
#include "volume.h"

#define ENTRIES_PER_SECTOR (SECTOR_SIZE / sizeof(struct entry))

/* A folder can have 65536 entries at most. */
#define MAX_FOLDER_SECTORS (65536 / ENTRIES_PER_SECTOR)

#define ENTRY_END     0x00
#define ENTRY_DELETED 0xE5
#define ENTRY_IS_E5   0x05      /* the name really does start with 0xE5 */

#define LOWERCASE_BASE      0x08
#define LOWERCASE_EXTENSION 0x10

/* January 1, 1980. The kernel doesn't know what day it is. */
#define FIRST_DATE 0x0021

/* A short name has 8 characters, and 3 more for what comes after the dot. */
#define SHORT_SIZE 11
#define BASE_SIZE  8

/* Long names were added later, as extra entries in front of the real one. */
struct long_entry {
    uint8_t  order;             /* counts down to 1 */
    uint16_t part_1[5];
    uint8_t  attributes;
    uint8_t  type;
    uint8_t  checksum;          /* of the short name it belongs to */
    uint16_t part_2[6];
    uint16_t zero;
    uint16_t part_3[2];
} __attribute__((packed));

#define LONG_FIRST      0x40
#define LONG_ORDER      0x1F
#define LONG_MAX_PIECES 20
#define LONG_PIECE_SIZE 13
#define LONG_MAX_LENGTH 255

/* All the pieces, and then the real one. */
#define MAX_ENTRIES (LONG_MAX_PIECES + 1)

/* The long name as far as we've read it. */
struct long_name {
    char    text[FAT_NAME_SIZE];
    int     missing;            /* pieces, or -1 if this isn't a valid name */
    uint8_t checksum;
};

/* Is called for every entry, even those that aren't in use. */
typedef bool entry_visitor(const struct entry *entry, uint32_t sector,
                           size_t index, void *context);

static enum fat_result walk_entries(uint32_t folder, entry_visitor *visit,
                                    void *context)
{
    struct entry entries[ENTRIES_PER_SECTOR];
    struct chain chain;

    if (folder == MAIN_FOLDER)
        chain_open_main(&chain);
    else
        chain_open(&chain, folder);

    /* Count along, because a damaged table could send us in circles. */
    for (size_t count = 0; count <= MAX_FOLDER_SECTORS; count++) {
        uint32_t sector = chain_next(&chain);

        if (sector == 0)
            return chain_is_complete(&chain) ? FAT_OK : FAT_DAMAGED;
        if (!disk_read(sector, 1, entries))
            return FAT_DAMAGED;
        for (size_t i = 0; i < ENTRIES_PER_SECTOR; i++)
            if (visit(&entries[i], sector, i, context))
                return FAT_OK;
    }
    return FAT_DAMAGED;
}

/* Has to be called for every entry in a row. */
static void add_to_place(struct place *place, uint32_t sector, size_t index)
{
    if (place->count == 0)
        place->first = index;
    place->sectors[(place->first + place->count) / ENTRIES_PER_SECTOR] = sector;
    place->count++;
}

/* Writes the entries that belong in one of the sectors of their place. */
static bool write_sector(const struct place *place, size_t i,
                         const struct entry *entries)
{
    struct entry sector[ENTRIES_PER_SECTOR];

    if (!disk_read(place->sectors[i], 1, sector))
        return false;
    for (size_t j = 0; j < place->count; j++)
        if ((place->first + j) / ENTRIES_PER_SECTOR == i)
            sector[(place->first + j) % ENTRIES_PER_SECTOR] = entries[j];
    return disk_write(place->sectors[i], 1, sector);
}

enum direction { FORWARDS, BACKWARDS };

/*
 * Only the last entry really counts, since the pieces of a long name mean
 * nothing without it. So it should be the last to come and the first to go, and
 * if the power fails halfway, the file is either there or not.
 */
static enum fat_result write_entries(const struct place *place,
                                     const struct entry *entries,
                                     enum direction direction)
{
    size_t last = (place->first + place->count - 1) / ENTRIES_PER_SECTOR;

    for (size_t i = 0; i <= last; i++) {
        /* Without this, the disk could still do it in another order. */
        if (i > 0 && !disk_flush())
            return FAT_DAMAGED;
        if (!write_sector(place, direction == FORWARDS ? i : last - i, entries))
            return FAT_DAMAGED;
    }
    return FAT_OK;
}

/* We only have the characters that the screen can show. */
static char to_ascii(uint16_t c)
{
    if (c == 0 || c == 0xFFFF)
        return '\0';
    return c >= ' ' && c < 127 ? (char)c : '?';
}

static char to_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static char to_upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

static uint8_t checksum(const char *short_name)
{
    uint8_t sum = 0;

    for (int i = 0; i < SHORT_SIZE; i++)
        sum = (uint8_t)((sum >> 1 | sum << 7) + (uint8_t)short_name[i]);
    return sum;
}

/* Returns false if this can't be part of a long name. */
static bool add_long_piece(struct long_name *name,
                           const struct long_entry *piece)
{
    int order = piece->order & LONG_ORDER;

    if (piece->order & LONG_FIRST) {
        name->missing  = order;
        name->checksum = piece->checksum;
        memset(name->text, 0, sizeof(name->text));
    }
    if (order == 0 || order > LONG_MAX_PIECES || order != name->missing ||
        piece->checksum != name->checksum) {
        name->missing = -1;
        return false;
    }

    char *to = name->text + (order - 1) * LONG_PIECE_SIZE;

    for (int i = 0; i < 5; i++)
        *to++ = to_ascii(piece->part_1[i]);
    for (int i = 0; i < 6; i++)
        *to++ = to_ascii(piece->part_2[i]);
    for (int i = 0; i < 2; i++)
        *to++ = to_ascii(piece->part_3[i]);
    name->missing--;
    return true;
}

/* Copies part of a short name, up to the spaces that fill it up. */
static char *copy_short(char *to, const char *from, int length, bool lowercase)
{
    while (length > 0 && from[length - 1] == ' ')
        length--;
    for (int i = 0; i < length; i++) {
        char c = to_ascii((uint8_t)from[i]);

        *to++ = lowercase ? to_lower(c) : c;
    }
    return to;
}

static void read_short_name(const struct entry *entry, char *name)
{
    char *end = copy_short(name, entry->name, BASE_SIZE,
                           entry->lowercase & LOWERCASE_BASE);

    if ((uint8_t)entry->name[0] == ENTRY_IS_E5)
        name[0] = '?';
    if (entry->name[BASE_SIZE] != ' ') {
        *end++ = '.';
        end = copy_short(end, entry->name + BASE_SIZE, SHORT_SIZE - BASE_SIZE,
                         entry->lowercase & LOWERCASE_EXTENSION);
    }
    *end = '\0';
}

struct item_walk {
    item_visitor    *visit;
    void            *context;
    struct long_name name;
    struct item      item;
};

static bool visit_entry(const struct entry *entry, uint32_t sector,
                        size_t index, void *context)
{
    struct item_walk *walk  = context;
    struct item      *item  = &walk->item;
    struct long_name *name  = &walk->name;
    uint8_t           first = (uint8_t)entry->name[0];

    if (first == ENTRY_END)
        return true;
    if (first != ENTRY_DELETED && entry->attributes == ATTRIBUTE_LONG_NAME) {
        const struct long_entry *piece = (const struct long_entry *)entry;

        if (piece->order & LONG_FIRST)
            item->place.count = 0;
        if (add_long_piece(name, piece))
            add_to_place(&item->place, sector, index);
        return false;
    }

    bool stop = false;

    if (first != ENTRY_DELETED && !(entry->attributes & ATTRIBUTE_LABEL)) {
        if (name->missing == 0 && name->checksum == checksum(entry->name)) {
            memcpy(item->file.name, name->text, sizeof(item->file.name));
        } else {
            read_short_name(entry, item->file.name);
            item->place.count = 0;
        }
        add_to_place(&item->place, sector, index);
        item->entry          = *entry;
        item->file.is_folder = entry->attributes & ATTRIBUTE_FOLDER;
        item->file.size      = entry->size;
        stop = walk->visit(item, walk->context);
    }

    name->missing     = -1;
    item->place.count = 0;
    return stop;
}

enum fat_result folder_walk(uint32_t folder, item_visitor *visit, void *context)
{
    struct item_walk walk = { .visit = visit, .context = context };

    walk.name.missing = -1;
    return walk_entries(folder, visit_entry, &walk);
}

struct search {
    const char  *name;
    size_t       length;
    struct item *result;
    bool         found;
};

static bool compare(const struct item *item, void *context)
{
    struct search *search = context;

    for (size_t i = 0; i < search->length; i++)
        if (to_lower(item->file.name[i]) != to_lower(search->name[i]))
            return false;
    if (item->file.name[search->length] != '\0')
        return false;

    *search->result = *item;
    search->found   = true;
    return true;
}

enum fat_result folder_find(uint32_t folder, const char *name, size_t length,
                            struct item *item)
{
    struct search   search = { .name = name, .length = length, .result = item };
    enum fat_result result = folder_walk(folder, compare, &search);

    return result == FAT_OK && !search.found ? FAT_NOT_FOUND : result;
}

static bool contains(const char *characters, char c)
{
    while (*characters)
        if (*characters++ == c)
            return true;
    return false;
}

bool folder_allows(const char *name, size_t length)
{
    if (length == 0 || length > LONG_MAX_LENGTH ||
        name[length - 1] == '.' || name[length - 1] == ' ')
        return false;

    for (size_t i = 0; i < length; i++)
        if (name[i] < ' ' || name[i] > '~' || contains("\"*/:<>?\\|", name[i]))
            return false;
    return true;
}

/* Copies what a short name can have. Returns false if that isn't everything. */
static bool shorten(char *to, size_t size, const char *from, size_t length)
{
    bool complete = true;

    for (size_t i = 0; i < length; i++) {
        char c = from[i];

        if (c == ' ' || c == '.' || size == 0) {
            complete = false;
            continue;
        }
        if (contains("+,;=[]", c)) {
            complete = false;
            c = '_';
        }
        *to++ = to_upper(c);
        size--;
    }
    return complete;
}

/* Returns where the extension starts, or the length if there is none. */
static size_t find_extension(const char *name, size_t length)
{
    size_t dot  = length;
    size_t base = 0;

    for (size_t i = 0; i < length; i++)
        if (name[i] == '.')
            dot = i;
    while (base < dot && (name[base] == '.' || name[base] == ' '))
        base++;

    /* In a name like ".profile", what's after the dot is all there is. */
    return dot < length && base < dot ? dot + 1 : length;
}

/* Returns false if the short name had to leave something out. */
static bool make_short_name(char *to, const char *name, size_t length)
{
    size_t extension = find_extension(name, length);
    size_t base      = extension < length ? extension - 1 : length;

    memset(to, ' ', SHORT_SIZE);

    bool complete = shorten(to, BASE_SIZE, name, base);

    return shorten(to + BASE_SIZE, SHORT_SIZE - BASE_SIZE, name + extension,
                   length - extension) && complete;
}

/* Short names that were cut off end in a number, like "PROGRA~1". */
struct numbers {
    const char *name;
    bool        is_taken;
    uint32_t    highest;
};

#define MAX_NUMBER 999999

static uint32_t read_number(const char *name, const char *wanted)
{
    int tilde = BASE_SIZE - 1;

    while (tilde >= 0 && name[tilde] != '~')
        tilde--;
    for (int i = 0; i < tilde; i++)
        if (name[i] != wanted[i])
            return 0;

    uint32_t number = 0;

    for (int i = tilde + 1; tilde >= 0 && i < BASE_SIZE; i++)
        if (name[i] >= '0' && name[i] <= '9')
            number = number * 10 + (uint32_t)(name[i] - '0');
    return number;
}

static bool compare_short(const struct entry *entry, uint32_t sector,
                          size_t index, void *context)
{
    struct numbers *numbers = context;

    (void)sector;
    (void)index;
    if (entry->name[0] == ENTRY_END)
        return true;
    if ((uint8_t)entry->name[0] == ENTRY_DELETED ||
        entry->attributes == ATTRIBUTE_LONG_NAME)
        return false;

    uint32_t number = read_number(entry->name, numbers->name);
    bool     same   = true;

    if (number > numbers->highest)
        numbers->highest = number;
    for (int i = 0; i < SHORT_SIZE; i++)
        same = same && entry->name[i] == numbers->name[i];
    numbers->is_taken = numbers->is_taken || same;
    return false;
}

static void add_number(char *name, uint32_t number)
{
    char   digits[BASE_SIZE];
    size_t count  = 0;
    size_t length = 0;

    do {
        digits[count++] = (char)('0' + number % 10);
        number /= 10;
    } while (number > 0);

    while (length < BASE_SIZE - 1 - count && name[length] != ' ')
        length++;
    name[length++] = '~';
    while (count > 0)
        name[length++] = digits[--count];
}

/* Every short name has to be different, even if nobody ever looks at them. */
static enum fat_result choose_short_name(uint32_t folder, char *to,
                                         const char *name, size_t length)
{
    bool            complete = make_short_name(to, name, length);
    struct numbers  numbers  = { .name = to };
    enum fat_result result   = walk_entries(folder, compare_short, &numbers);

    if (result != FAT_OK || (complete && !numbers.is_taken))
        return result;
    if (numbers.highest >= MAX_NUMBER)
        return FAT_FULL;
    add_number(to, numbers.highest + 1);
    return FAT_OK;
}

static uint16_t long_character(const char *name, size_t length, size_t i)
{
    if (i < length)
        return (uint8_t)name[i];
    return i == length ? 0 : 0xFFFF;
}

static struct long_entry make_long_piece(const char *name, size_t length,
                                         size_t order, uint8_t sum)
{
    size_t            i     = (order - 1) * LONG_PIECE_SIZE;
    struct long_entry piece = {
        .order      = (uint8_t)order,
        .attributes = ATTRIBUTE_LONG_NAME,
        .checksum   = sum,
    };

    if (i + LONG_PIECE_SIZE >= length)
        piece.order |= LONG_FIRST;
    for (int j = 0; j < 5; j++)
        piece.part_1[j] = long_character(name, length, i++);
    for (int j = 0; j < 6; j++)
        piece.part_2[j] = long_character(name, length, i++);
    for (int j = 0; j < 2; j++)
        piece.part_3[j] = long_character(name, length, i++);
    return piece;
}

/* Whether the short name says it all, so that a long one isn't needed. */
static bool is_same_name(const struct entry *entry, const char *name,
                         size_t length)
{
    char text[SHORT_SIZE + 2];

    read_short_name(entry, text);
    for (size_t i = 0; i < length; i++)
        if (text[i] != name[i])
            return false;
    return text[length] == '\0';
}

/* Returns how many entries there are now. The last one is the real one. */
static size_t make_entries(struct entry *entries, const struct entry *entry,
                           const char *name, size_t length)
{
    size_t  pieces = (length + LONG_PIECE_SIZE - 1) / LONG_PIECE_SIZE;
    uint8_t sum    = checksum(entry->name);

    if (is_same_name(entry, name, length))
        pieces = 0;
    for (size_t i = 0; i < pieces; i++) {
        struct long_entry piece = make_long_piece(name, length, pieces - i, sum);

        memcpy(&entries[i], &piece, sizeof(piece));
    }
    entries[pieces] = *entry;
    return pieces + 1;
}

struct room {
    size_t       needed;
    bool         is_past_end;
    bool         found;
    struct place place;
    struct place new_end;       /* empty if nothing has to change there */
};

static bool look_for_room(const struct entry *entry, uint32_t sector,
                          size_t index, void *context)
{
    struct room *room  = context;
    uint8_t      first = (uint8_t)entry->name[0];

    /* What comes after the end could be anything, and now it's the end. */
    if (room->found) {
        if (first != ENTRY_END)
            add_to_place(&room->new_end, sector, index);
        return true;
    }

    if (first == ENTRY_END)
        room->is_past_end = true;
    if (!room->is_past_end && first != ENTRY_DELETED) {
        room->place.count = 0;
        return false;
    }

    add_to_place(&room->place, sector, index);
    room->found = room->place.count == room->needed;
    return room->found && !room->is_past_end;
}

static bool count_entry(const struct entry *entry, uint32_t sector,
                        size_t index, void *context)
{
    size_t *count = context;

    (void)entry;
    (void)sector;
    (void)index;
    ++*count;
    return false;
}

/* The main folder has a fixed size, but the others can get longer. */
static enum fat_result grow(uint32_t folder)
{
    size_t          count  = 0;
    enum fat_result result = walk_entries(folder, count_entry, &count);

    if (result != FAT_OK)
        return result;
    if (folder == MAIN_FOLDER ||
        count * sizeof(struct entry) + volume_cluster_size() >
            MAX_FOLDER_SECTORS * SECTOR_SIZE)
        return FAT_FULL;
    result = chain_grow(folder);
    return result == FAT_OK && !chain_save() ? FAT_DAMAGED : result;
}

static enum fat_result find_room(uint32_t folder, size_t count,
                                 struct room *room)
{
    for (;;) {
        *room = (struct room){ .needed = count };

        enum fat_result result = walk_entries(folder, look_for_room, room);

        if (result == FAT_OK && room->found)
            return FAT_OK;
        if (result == FAT_OK)
            result = grow(folder);
        if (result != FAT_OK)
            return result;
    }
}

static enum fat_result mark_end(const struct place *place)
{
    static const struct entry end;
    enum fat_result           result = write_entries(place, &end, FORWARDS);

    return result == FAT_OK && !disk_flush() ? FAT_DAMAGED : result;
}

enum fat_result folder_add(uint32_t folder, const char *name, size_t length,
                           struct entry *entry)
{
    struct entry    entries[MAX_ENTRIES];
    struct room     room;
    enum fat_result result = choose_short_name(folder, entry->name, name, length);

    if (result != FAT_OK)
        return result;

    size_t count = make_entries(entries, entry, name, length);

    result = find_room(folder, count, &room);
    if (result == FAT_OK && room.new_end.count > 0)
        result = mark_end(&room.new_end);
    return result == FAT_OK ? write_entries(&room.place, entries, FORWARDS)
                            : result;
}

enum fat_result folder_update(const struct item *item)
{
    size_t       last  = item->place.first + item->place.count - 1;
    struct place place = {
        .sectors = { item->place.sectors[last / ENTRIES_PER_SECTOR] },
        .first   = last % ENTRIES_PER_SECTOR,
        .count   = 1,
    };

    return write_entries(&place, &item->entry, FORWARDS);
}

enum fat_result folder_remove(const struct item *item)
{
    struct entry deleted[MAX_ENTRIES] = { 0 };

    for (size_t i = 0; i < item->place.count; i++)
        deleted[i].name[0] = (char)ENTRY_DELETED;
    return write_entries(&item->place, deleted, BACKWARDS);
}

struct entry folder_new_entry(uint8_t attributes, uint32_t cluster,
                              uint32_t size)
{
    return (struct entry){
        .attributes   = attributes,
        .created_date = FIRST_DATE,
        .used_date    = FIRST_DATE,
        .changed_date = FIRST_DATE,
        .cluster      = (uint16_t)cluster,
        .size         = size,
    };
}

void folder_add_links(struct entry *entries, uint32_t folder, uint32_t parent)
{
    entries[0] = folder_new_entry(ATTRIBUTE_FOLDER, folder, 0);
    entries[1] = folder_new_entry(ATTRIBUTE_FOLDER, parent, 0);
    memset(entries[0].name, ' ', SHORT_SIZE);
    memset(entries[1].name, ' ', SHORT_SIZE);
    memcpy(entries[0].name, ".", 1);
    memcpy(entries[1].name, "..", 2);
}
