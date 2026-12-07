/* Valida a captura/aplicação do save e os bloqueios de combate e interação. */
#include "game.h"
#include "plant_data.h"

#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void event(unsigned int type, int value)
{
    PlayAutomationEvent((AutomationEvent){.type = type, .params = {value, 0, 0, 0}});
}

static void tick(Game *game)
{
    game_update(game);
    BeginDrawing();
    ClearBackground(BLACK);
    EndDrawing();
}

static void key(Game *game, int code)
{
    event(2, code);
    tick(game);
    event(1, code);
    tick(game);
    tick(game);
}

static void clear_saves(Game *game)
{
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) save_game_remove(&game->saves, i);
    save_store_refresh(&game->saves);
}

static void setup_exploration(Game *game)
{
    game->screen = GAME_EXPLORATION;
    game->input_blocked = false;
    game->encounter = WORLD_ENCOUNTER_NONE;
    game->general_menu = (GeneralMenu){0};
    game->world = (World){0};
    world_init(&game->world);
    world_return_to_courtyard(&game->world, &game->player.feet);
    game->campaign = (CampaignSession){0};
    snprintf(game->campaign.player_name, sizeof game->campaign.player_name, "Jasmim");
    game->campaign.trainer = TRAINER_FEMALE;
    game->campaign.has_team = true;
    game->campaign.has_formula = true;
    Team_SelectSpecies(&game->campaign.team, 0, SPECIES_CACTUS);
    Team_SelectSpecies(&game->campaign.team, 1, SPECIES_SUNFLOWER);
    game->campaign.team.active_index = 0;
    game->campaign.formulas[0] = (LogicFormula){LOGIC_OWN_LOW_HP, LOGIC_ENEMY_STATUS, LOGIC_AND};
    game->campaign.boosted_move_indices[0] = 1;
    Inventory_Init(&game->campaign.inventory);
    assert(Inventory_Add(&game->campaign.inventory, ITEM_HEAL_SAP, 2) == 1);
    game->run = (RunStats){.active = true, .elapsed = 47.0, .damage_taken = 12};
    game->logic_setup = (LogicSetupScreen){0};
    game->active_slot = -1;
    game->pending_slot = -1;
}

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280, 720, "Verificação do fluxo de saves");
    assert(IsWindowReady());
    SetExitKey(KEY_NULL);

    Game game;
    game_init(&game);
    clear_saves(&game);
    setup_exploration(&game);

    int full_hp = game.campaign.team.plants[1].current_hp;
    game.campaign.team.plants[1].current_hp = full_hp - 60;
    game.world.location = WORLD_BASEMENT;
    game.world.water = true;
    game.world.light = true;
    game.world.guardian_defeated = true;
    game.world.relay_mask = 0x5u;
    game.logic_setup.questions_seen_mask = 0x6u;
    game.player.feet = (Vector2){620.0f, 420.0f};
    game.player.facing = FACING_EAST;
    world_place(&game.world, WORLD_BASEMENT, game.player.feet);

    assert(game_can_save(&game));
    assert(game_save_slot(&game, 0));
    assert(game.active_slot == 0);
    assert(game.saves.slots[0].occupied);
    assert(strcmp(game.saves.slots[0].player_name, "Jasmim") == 0);
    assert(game.saves.slots[0].team_count == 2);
    assert(game.saves.slots[0].item_count == 1);

    /* Estraga o estado em memória para garantir que a leitura o substitui. */
    game.campaign.team.plants[1].current_hp = full_hp;
    game.campaign.player_name[0] = '\0';
    game.world.location = WORLD_EXTERIOR;
    game.world.water = false;
    game.world.light = false;
    game.world.guardian_defeated = false;
    game.world.relay_mask = 0;
    game.logic_setup.questions_seen_mask = 0;
    game.player.feet = (Vector2){10.0f, 10.0f};
    game.player.facing = FACING_SOUTH;

    assert(game_load_slot(&game, 0));
    assert(game.screen == GAME_EXPLORATION);
    assert(strcmp(game.campaign.player_name, "Jasmim") == 0);
    assert(game.campaign.team.plants[1].current_hp == full_hp - 60);
    assert(game.world.location == WORLD_BASEMENT);
    assert(game.world.water && game.world.light && game.world.guardian_defeated);
    assert(game.world.relay_mask == 0x5u);
    assert(game.logic_setup.questions_seen_mask == 0x6u);
    assert(fabsf(game.player.feet.x - 620.0f) < 0.01f);
    assert(fabsf(game.player.feet.y - 420.0f) < 0.01f);
    assert(game.player.facing == FACING_EAST);
    assert(game.active_slot == 0);
    assert(Inventory_Count(&game.campaign.inventory, ITEM_HEAL_SAP) == 2);

    /* Combates e interações recusam salvar e carregar sem alterar a sessão. */
    game.screen = GAME_BATTLE;
    assert(!game_can_save(&game));
    assert(!game_load_slot(&game, 0));
    setup_exploration(&game);
    game.world.dialogue_title = "Íris";
    assert(!game_can_save(&game));
    assert(!game_save_slot(&game, 0));
    game.world.dialogue_title = NULL;
    game.world.logic_quiz_open = true;
    assert(!game_can_save(&game));
    game.world.logic_quiz_open = false;
    game.world.relay_panel_open = true;
    assert(!game_can_save(&game));
    game.world.relay_panel_open = false;
    game.world.completed = true;
    assert(!game_can_save(&game));
    game.world.completed = false;

    /* A tela inicial pode carregar mesmo sem estar em exploração. */
    game.screen = GAME_SAVE_SELECT;
    assert(game_can_load(&game));
    assert(game_load_slot(&game, 0));
    assert(game.screen == GAME_EXPLORATION);

    /* Sem saves, ENTER começa direto no ranking e reserva o 1º espaço. */
    clear_saves(&game);
    game.screen = GAME_MENU;
    game.input_blocked = false;
    game.menu.input_blocked = false;
    game.pending_slot = -1;
    key(&game, KEY_ENTER);
    assert(game.screen == GAME_LEADERBOARD);
    assert(game.pending_slot == 0);

    /* BACKSPACE também inicia uma campanha nova, direto na seleção. */
    game.screen = GAME_MENU;
    game.input_blocked = false;
    game.menu.input_blocked = false;
    game.pending_slot = -1;
    key(&game, KEY_BACKSPACE);
    assert(game.screen == GAME_TRAINER_SELECT);
    assert(game.pending_slot == 0);

    /* Com um save ocupado, ENTER abre a escolha de carregar. */
    setup_exploration(&game);
    assert(game_save_slot(&game, 0));
    game.screen = GAME_MENU;
    game.input_blocked = false;
    game.menu.input_blocked = false;
    key(&game, KEY_ENTER);
    assert(game.screen == GAME_SAVE_SELECT);
    assert(game.save_select.mode == SAVE_SELECT_MODE_LOAD);
    assert(game.save_select.cursor == 0);
    key(&game, KEY_ESCAPE);
    assert(game.screen == GAME_MENU);

    /* BACKSPACE oferece os três espaços para a nova campanha. */
    key(&game, KEY_BACKSPACE);
    assert(game.screen == GAME_SAVE_SELECT);
    assert(game.save_select.mode == SAVE_SELECT_MODE_NEW);
    assert(game.save_select.cursor == 1); /* Primeiro espaço vazio. */
    key(&game, KEY_ENTER);
    assert(game.screen == GAME_TRAINER_SELECT);
    assert(game.pending_slot == 1);

    /* ENTER na escolha de carregar restaura o progresso do espaço. */
    game.screen = GAME_MENU;
    game.input_blocked = false;
    game.menu.input_blocked = false;
    key(&game, KEY_ENTER);
    assert(game.screen == GAME_SAVE_SELECT);
    key(&game, KEY_ENTER);
    assert(game.screen == GAME_EXPLORATION);
    assert(game.active_slot == 0);
    assert(strcmp(game.campaign.player_name, "Jasmim") == 0);

    /* F2 e F3 abrem as páginas do menu geral durante a exploração. */
    setup_exploration(&game);
    assert(game_save_slot(&game, 0));
    key(&game, KEY_F2);
    assert(game.general_menu.open && game.general_menu.page == GENERAL_MENU_PAGE_SAVE);
    /* Grava em outro espaço pela própria página. */
    game.general_menu.page_cursor = 1;
    int before_messages = game.general_menu.message[0];
    key(&game, KEY_ENTER);
    assert(game.saves.slots[1].occupied);
    assert(game.general_menu.message[0] != '\0' && before_messages == 0);
    key(&game, KEY_ESCAPE); /* Volta ao menu principal. */
    assert(game.general_menu.open && game.general_menu.page == GENERAL_MENU_PAGE_MAIN);
    key(&game, KEY_ESCAPE);
    assert(!game.general_menu.open);
    key(&game, KEY_F3);
    assert(game.general_menu.open && game.general_menu.page == GENERAL_MENU_PAGE_LOAD);
    game.general_menu.page_cursor = 0;
    key(&game, KEY_ENTER);
    assert(!game.general_menu.open && game.screen == GAME_EXPLORATION);
    assert(game.active_slot == 0);

    clear_saves(&game);
    game_shutdown(&game);
    CloseWindow();
    puts("Saves: captura, restauração, localização, itens, bloqueios e tela inicial verificados.");
    return 0;
}
