/* Grava e lê os três espaços de salvamento em arquivos binários versionados. */
#include "save_game.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#define save_mkdir(path) _mkdir(path)
#else
#include <sys/stat.h>
#define save_mkdir(path) mkdir(path, 0755)
#endif

#define SAVE_MAGIC 0x50585031u /* "PXP1" */
#define SAVE_VERSION 3u

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t payload_size;
    uint32_t checksum;
    SaveData data;
} SaveFile;

static uint32_t checksum_bytes(const void *data, size_t size)
{
    const unsigned char *bytes = data;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; i++) {
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

static bool ensure_directory(const char *directory)
{
    if (!directory || !directory[0]) return false;
    char parent[SAVE_DIRECTORY_CAPACITY];
    snprintf(parent, sizeof parent, "%s", directory);
    for (char *cursor = parent + 1; *cursor; cursor++) {
        if (*cursor != '/' && *cursor != '\\') continue;
        char separator = *cursor;
        *cursor = '\0';
        if (save_mkdir(parent) != 0 && errno != EEXIST) return false;
        *cursor = separator;
        while (cursor[1] == '/' || cursor[1] == '\\') cursor++;
    }
    if (save_mkdir(parent) != 0 && errno != EEXIST) return false;
    return true;
}

static void slot_path(const SaveStore *store, int slot, char *output, size_t capacity)
{
    snprintf(output, capacity, "%s/slot%d.sav", store->directory, slot + 1);
}

static int clamp_int(int value, int minimum, int maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

/* Rejeita contagens fora dos limites mesmo quando o arquivo foi adulterado. */
static void sanitize_save(SaveData *data)
{
    data->player_name[sizeof data->player_name - 1] = '\0';
    if (data->trainer < 0 || data->trainer >= TRAINER_COUNT) data->trainer = TRAINER_MALE;
    data->team.count = clamp_int(data->team.count, 0, MAX_TEAM_SIZE);
    if (data->team.count == 0) data->team.active_index = 0;
    else data->team.active_index = clamp_int(data->team.active_index, 0, data->team.count - 1);
    for (int i = 0; i < MAX_TEAM_SIZE; i++) {
        Plant *plant = &data->team.plants[i];
        plant->name_pt[sizeof plant->name_pt - 1] = '\0';
        plant->level = clamp_int(plant->level, PLANT_MIN_LEVEL, PLANT_MAX_LEVEL);
        if (plant->experience < 0) plant->experience = 0;
        int needed = Plant_GetExperienceToNextLevel(plant->level);
        if (needed > 0 && plant->experience >= needed) plant->experience = needed - 1;
        if (plant->level >= PLANT_MAX_LEVEL) plant->experience = 0;
        plant->status_count = clamp_int(plant->status_count, 0, PLANT_STATUS_COUNT);
        for (int j = 0; j < PLANT_STATUS_COUNT; j++) {
            if (plant->statuses[j].type < 0 || plant->statuses[j].type >= PLANT_STATUS_COUNT)
                plant->statuses[j].type = PLANT_STATUS_POISON;
        }
        data->boosted_move_indices[i] = clamp_int(data->boosted_move_indices[i], -1, MAX_MOVES - 1);
    }
    data->inventory.count = clamp_int(data->inventory.count, 0, INVENTORY_CAPACITY);
    if (data->money < 0) data->money = 0;
    for (int i = 0; i < INVENTORY_CAPACITY; i++) {
        InventorySlot *slot = &data->inventory.slots[i];
        if (slot->item_id < 0 || slot->item_id >= ITEM_COUNT) {
            slot->item_id = ITEM_HEAL_SAP;
            slot->quantity = 0;
        }
        if (slot->quantity < 0) slot->quantity = 0;
    }
    if (data->location < 0 || data->location >= WORLD_LOCATION_COUNT)
        data->location = WORLD_EXTERIOR;
    if (data->facing < 0 || data->facing > FACING_NORTH) data->facing = FACING_SOUTH;
    data->relay_step = clamp_int(data->relay_step, 0, WORLD_RELAY_RULE_COUNT - 1);
}

bool save_game_write(const SaveStore *store, int slot, const SaveData *data)
{
    if (!store || !data || slot < 0 || slot >= SAVE_SLOT_COUNT) return false;
    if (!ensure_directory(store->directory)) return false;

    SaveFile file;
    memset(&file, 0, sizeof file);
    file.magic = SAVE_MAGIC;
    file.version = SAVE_VERSION;
    file.payload_size = (uint32_t)sizeof(SaveData);
    file.data = *data;
    sanitize_save(&file.data);
    file.checksum = checksum_bytes(&file.data, sizeof file.data);

    char path[SAVE_DIRECTORY_CAPACITY + 32];
    char temporary[SAVE_DIRECTORY_CAPACITY + 40];
    slot_path(store, slot, path, sizeof path);
    snprintf(temporary, sizeof temporary, "%s.tmp", path);

    FILE *file_handle = fopen(temporary, "wb");
    if (!file_handle) return false;
    bool written = fwrite(&file, sizeof file, 1, file_handle) == 1;
    if (fclose(file_handle) != 0) written = false;
    if (!written) {
        remove(temporary);
        return false;
    }
    remove(path);
    if (rename(temporary, path) != 0) {
        remove(temporary);
        return false;
    }
    return true;
}

bool save_game_read(const SaveStore *store, int slot, SaveData *data)
{
    if (!store || !data || slot < 0 || slot >= SAVE_SLOT_COUNT) return false;
    char path[SAVE_DIRECTORY_CAPACITY + 32];
    slot_path(store, slot, path, sizeof path);
    FILE *file_handle = fopen(path, "rb");
    if (!file_handle) return false;

    SaveFile file;
    bool read = fread(&file, sizeof file, 1, file_handle) == 1;
    fclose(file_handle);
    if (!read) return false;
    if (file.magic != SAVE_MAGIC || file.version != SAVE_VERSION ||
        file.payload_size != (uint32_t)sizeof(SaveData) ||
        file.checksum != checksum_bytes(&file.data, sizeof file.data))
        return false;

    *data = file.data;
    sanitize_save(data);
    return true;
}

bool save_game_remove(const SaveStore *store, int slot)
{
    if (!store || slot < 0 || slot >= SAVE_SLOT_COUNT) return false;
    char path[SAVE_DIRECTORY_CAPACITY + 32];
    slot_path(store, slot, path, sizeof path);
    return remove(path) == 0;
}

static void refresh_slot(SaveStore *store, int slot)
{
    SaveSlotInfo *info = &store->slots[slot];
    *info = (SaveSlotInfo){.location = WORLD_EXTERIOR};
    SaveData data;
    if (!save_game_read(store, slot, &data)) return;
    info->occupied = true;
    info->has_team = data.has_team;
    snprintf(info->player_name, sizeof info->player_name, "%s", data.player_name);
    info->trainer = data.trainer;
    info->team_count = data.team.count;
    info->item_count = data.inventory.count;
    info->elapsed = data.run_elapsed;
    info->location = data.location;
    info->completed = data.completed;
    info->guardian_defeated = data.guardian_defeated;
}

void save_store_refresh(SaveStore *store)
{
    if (!store) return;
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) refresh_slot(store, i);
}

void save_store_init(SaveStore *store, const char *directory)
{
    if (!store) return;
    *store = (SaveStore){0};
    if (directory && directory[0]) {
        snprintf(store->directory, sizeof store->directory, "%s", directory);
        size_t length = strlen(store->directory);
        while (length > 0 && (store->directory[length - 1] == '/' ||
                              store->directory[length - 1] == '\\')) {
            store->directory[--length] = '\0';
        }
    }
    if (!store->directory[0]) snprintf(store->directory, sizeof store->directory, "saves");
    save_store_refresh(store);
}

bool save_store_has_any(const SaveStore *store)
{
    if (!store) return false;
    for (int i = 0; i < SAVE_SLOT_COUNT; i++)
        if (store->slots[i].occupied) return true;
    return false;
}

int save_store_first_empty(const SaveStore *store)
{
    if (!store) return 0;
    for (int i = 0; i < SAVE_SLOT_COUNT; i++)
        if (!store->slots[i].occupied) return i;
    return 0;
}

int save_store_default_cursor(const SaveStore *store, int preferred)
{
    if (!store) return 0;
    if (preferred >= 0 && preferred < SAVE_SLOT_COUNT) return preferred;
    return save_store_first_empty(store);
}
