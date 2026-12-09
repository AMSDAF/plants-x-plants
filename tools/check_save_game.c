/* Verifica gravação, leitura, resumos e rejeição de arquivos corrompidos. */
#include "save_game.h"
#include "plant_data.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void corrupt_slot(const SaveStore *store, int slot)
{
    char path[SAVE_DIRECTORY_CAPACITY + 32];
    snprintf(path, sizeof path, "%s/slot%d.sav", store->directory, slot + 1);
    FILE *file = fopen(path, "wb");
    assert(file);
    const char garbage[] = "arquivo invalido";
    assert(fwrite(garbage, sizeof garbage, 1, file) == 1);
    assert(fclose(file) == 0);
}

int main(void)
{
    SaveStore store;
    save_store_init(&store, "build/save_game_check");
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) save_game_remove(&store, i);
    save_store_refresh(&store);
    assert(!save_store_has_any(&store));
    assert(save_store_first_empty(&store) == 0);

    SaveData data = {0};
    snprintf(data.player_name, sizeof data.player_name, "Pessegueiro");
    data.trainer = TRAINER_FEMALE;
    data.has_team = true;
    data.has_formula = true;
    data.team.active_index = 1;
    assert(Team_SelectSpecies(&data.team, 0, SPECIES_CACTUS));
    assert(Team_SelectSpecies(&data.team, 1, SPECIES_SUNFLOWER));
    assert(Plant_AddExperience(&data.team.plants[0], 453) == 6);
    assert(data.team.plants[0].level == 7 && data.team.plants[0].experience == 12);
    Plant_SetLevel(&data.team.plants[1], PLANT_MAX_LEVEL);
    data.team.plants[1].current_hp = 17;
    data.team.plants[1].statuses[0] = (PlantStatus){PLANT_STATUS_POISON, 3, 1.0f, -1, -1};
    data.team.plants[1].status_count = 1;
    Inventory_Init(&data.inventory);
    assert(Inventory_Add(&data.inventory, ITEM_HEAL_SAP, 2) == 1);
    assert(Inventory_Add(&data.inventory, ITEM_KEY_SEED, 1) == 1);
    data.money = 260;
    data.formulas[0] = (LogicFormula){LOGIC_OWN_LOW_HP, LOGIC_ENEMY_STATUS, LOGIC_AND};
    data.formulas[1] = (LogicFormula){LOGIC_ENEMY_LOW_HP, LOGIC_ENEMY_FASTER, LOGIC_OR};
    data.boosted_move_indices[0] = 2;
    data.boosted_move_indices[1] = -1;
    data.run_active = true;
    data.run_elapsed = 91.5;
    data.run_damage = 44;
    data.location = WORLD_BASEMENT;
    data.feet = (Vector2){512.0f, 384.0f};
    data.facing = FACING_WEST;
    data.water = true;
    data.light = true;
    data.gate_unlocked = true;
    data.guardian_defeated = true;
    data.completed = false;
    data.npc_introduced[1] = true;
    data.npc_help_thanked[2] = true;
    data.logic_move_mask = 0x3u;
    data.relay_mask = 0x5u;
    data.relay_attempts = 2;
    data.relay_step = 1;
    data.questions_seen_mask = 0x6u;

    assert(save_game_write(&store, 1, &data));
    save_store_refresh(&store);
    assert(save_store_has_any(&store));
    assert(store.slots[1].occupied);
    assert(strcmp(store.slots[1].player_name, "Pessegueiro") == 0);
    assert(store.slots[1].team_count == 2);
    assert(store.slots[1].item_count == 2);
    assert(store.slots[1].location == WORLD_BASEMENT);
    assert(store.slots[1].guardian_defeated);
    assert(!store.slots[0].occupied && !store.slots[2].occupied);
    assert(save_store_first_empty(&store) == 0);

    SaveData loaded = {0};
    assert(save_game_read(&store, 1, &loaded));
    assert(strcmp(loaded.player_name, "Pessegueiro") == 0);
    assert(loaded.trainer == TRAINER_FEMALE);
    assert(loaded.team.count == 2 && loaded.team.active_index == 1);
    assert(loaded.team.plants[0].level == 7 && loaded.team.plants[0].experience == 12);
    assert(loaded.team.plants[1].level == PLANT_MAX_LEVEL);
    assert(loaded.team.plants[1].current_hp == 17);
    assert(loaded.team.plants[1].status_count == 1);
    assert(loaded.team.plants[1].statuses[0].type == PLANT_STATUS_POISON);
    assert(Inventory_Count(&loaded.inventory, ITEM_HEAL_SAP) == 2);
    assert(loaded.money == 260);
    assert(loaded.formulas[0].left == LOGIC_OWN_LOW_HP);
    assert(loaded.boosted_move_indices[0] == 2);
    assert(loaded.run_active && loaded.run_elapsed == 91.5 && loaded.run_damage == 44);
    assert(loaded.feet.x == 512.0f && loaded.feet.y == 384.0f);
    assert(loaded.location == WORLD_BASEMENT && loaded.facing == FACING_WEST);
    assert(loaded.water && loaded.light && loaded.gate_unlocked && loaded.guardian_defeated);
    assert(loaded.npc_introduced[1] && loaded.npc_help_thanked[2]);
    assert(loaded.logic_move_mask == 0x3u && loaded.relay_mask == 0x5u);
    assert(loaded.relay_attempts == 2 && loaded.relay_step == 1);
    assert(loaded.questions_seen_mask == 0x6u);

    corrupt_slot(&store, 1);
    assert(!save_game_read(&store, 1, &loaded));
    save_store_refresh(&store);
    assert(!store.slots[1].occupied);
    assert(!save_store_has_any(&store));

    assert(save_game_write(&store, 0, &data));
    assert(save_game_write(&store, 2, &data));
    save_store_refresh(&store);
    assert(save_store_first_empty(&store) == 1);
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) assert(save_game_remove(&store, i));
    save_store_refresh(&store);
    assert(!save_store_has_any(&store));

    puts("Saves: gravação, leitura, resumos, slots e arquivo corrompido verificados.");
    return 0;
}
