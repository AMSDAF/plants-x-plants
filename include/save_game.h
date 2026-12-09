/* Persiste e recupera o progresso da campanha em três espaços de salvamento. */
#ifndef SAVE_GAME_H
#define SAVE_GAME_H

#include <stdbool.h>
#include "battle.h"
#include "item.h"
#include "name_entry_screen.h"
#include "player.h"
#include "raylib.h"
#include "world.h"

#define SAVE_SLOT_COUNT 3
#define SAVE_DIRECTORY_CAPACITY 256

/* Dados persistentes da partida; campos transitórios de interface não entram. */
typedef struct {
    char player_name[PLAYER_NAME_CAPACITY];
    Trainer trainer;
    bool has_team;
    bool has_formula;
    Team team;
    Inventory inventory;
    LogicFormula formulas[MAX_TEAM_SIZE];
    int boosted_move_indices[MAX_TEAM_SIZE];
    int money;

    bool run_active;
    double run_elapsed;
    long long run_damage;

    WorldLocation location;
    Vector2 feet;
    Facing facing;

    bool water;
    bool light;
    bool maintenance_key;
    bool basement_visited;
    bool alarm;
    bool gate_unlocked;
    bool guardian_defeated;
    bool entrance_sign_read;
    bool canal_note;
    bool alarm_note;
    bool north_channel;
    bool south_channel;
    bool drain_open;
    bool completed;
    bool npc_introduced[WORLD_NPC_COUNT];
    bool npc_help_thanked[WORLD_NPC_COUNT];
    unsigned int logic_move_mask;
    unsigned int relay_mask;
    unsigned int relay_attempts;
    int relay_step;
    unsigned int questions_seen_mask;
} SaveData;

/* Resumo somente de leitura exibido na escolha de espaço. */
typedef struct {
    bool occupied;
    bool has_team;
    char player_name[PLAYER_NAME_CAPACITY];
    Trainer trainer;
    int team_count;
    int item_count;
    double elapsed;
    WorldLocation location;
    bool completed;
    bool guardian_defeated;
} SaveSlotInfo;

/* Diretório e resumos dos três espaços; evita caminhos fixos pelo computador. */
typedef struct {
    char directory[SAVE_DIRECTORY_CAPACITY];
    SaveSlotInfo slots[SAVE_SLOT_COUNT];
} SaveStore;

void save_store_init(SaveStore *store, const char *directory);
void save_store_refresh(SaveStore *store);
bool save_store_has_any(const SaveStore *store);
int save_store_first_empty(const SaveStore *store);
int save_store_default_cursor(const SaveStore *store, int preferred);

bool save_game_write(const SaveStore *store, int slot, const SaveData *data);
bool save_game_read(const SaveStore *store, int slot, SaveData *data);
bool save_game_remove(const SaveStore *store, int slot);

#endif /* SAVE_GAME_H */
