/* Coordena telas, transições e o ciclo de vida dos recursos gráficos. */
#include "game.h"
#include "ui_theme.h"
#include "plant_data.h"
#include "game_audio.h"
#include "leaderboard.h"
#include "input_map.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

/* As verificações trocam apenas o diretório para não tocar no progresso real. */
#ifndef PXP_SAVE_DIRECTORY
#define PXP_SAVE_DIRECTORY "data/saves"
#endif

static void change_screen(Game *game, GameScreen screen)
{
    game->screen = screen;
    game->input_blocked = true;
    menu_screen_reset_input(&game->menu);
    game->trainer_select.pressed = -1;
    game->player.moving = false;
    game->player.walk_time = 0;
    /* Descarta eventos enfileirados; entradas mantidas aguardam soltura. */
    while (GetKeyPressed() != 0) {}
    while (GetCharPressed() != 0) {}
}

static bool transition_input_down(void)
{
    return input_any_down();
}

/* Só a conclusão registra recorde; saídas e derrotas encerram a medição sem salvar. */
static void finish_run(Game *game)
{
    if (!game->run.active) return;
    game->run.active = false;
    long long time_ms = (long long)(game->run.elapsed * 1000.0 + 0.5);
    leaderboard_add(game->campaign.player_name, time_ms, game->run.damage_taken);
}

static void update_run_clock(Game *game)
{
    if (!game->run.active || game->screen == GAME_ENDING || game->screen == GAME_DEFEAT) return;
    double dt = GetFrameTime();
    if (dt > 0) game->run.elapsed += dt;
}

/* Copia somente o que deve sobreviver ao fechamento; diálogos e cursores ficam de fora. */
static void capture_save(const Game *game, SaveData *data)
{
    *data = (SaveData){0};
    snprintf(data->player_name, sizeof data->player_name, "%s", game->campaign.player_name);
    data->trainer = game->campaign.trainer;
    data->has_team = game->campaign.has_team;
    data->has_formula = game->campaign.has_formula;
    data->team = game->campaign.team;
    data->inventory = game->campaign.inventory;
    data->money = game->campaign.money;
    for (int i = 0; i < MAX_TEAM_SIZE; i++) {
        data->formulas[i] = game->campaign.formulas[i];
        data->boosted_move_indices[i] = game->campaign.boosted_move_indices[i];
    }

    data->run_active = game->run.active;
    data->run_elapsed = game->run.elapsed;
    data->run_damage = game->run.damage_taken;

    const World *world = &game->world;
    data->location = world->location;
    data->feet = game->player.feet;
    data->facing = game->player.facing;
    data->water = world->water;
    data->light = world->light;
    data->maintenance_key = world->maintenance_key;
    data->basement_visited = world->basement_visited;
    data->alarm = world->alarm;
    data->gate_unlocked = world->gate_unlocked;
    data->guardian_defeated = world->guardian_defeated;
    data->entrance_sign_read = world->entrance_sign_read;
    data->canal_note = world->canal_note;
    data->alarm_note = world->alarm_note;
    data->north_channel = world->north_channel;
    data->south_channel = world->south_channel;
    data->drain_open = world->drain_open;
    data->completed = world->completed;
    for (int i = 0; i < WORLD_NPC_COUNT; i++) {
        data->npc_introduced[i] = world->npc_introduced[i];
        data->npc_help_thanked[i] = world->npc_help_thanked[i];
    }
    data->logic_move_mask = world->logic_move_mask;
    data->relay_mask = world->relay_mask;
    data->relay_attempts = world->relay_attempts;
    data->relay_step = world->relay_step;
    data->questions_seen_mask = game->logic_setup.questions_seen_mask;
}

/* Recompõe a sessão e recalcula limites/câmera a partir do local gravado. */
static void apply_save(Game *game, const SaveData *data, int slot)
{
    game->campaign = (CampaignSession){0};
    snprintf(game->campaign.player_name, sizeof game->campaign.player_name, "%s",
             data->player_name);
    game->campaign.trainer = data->trainer;
    game->campaign.has_team = data->has_team;
    game->campaign.has_formula = data->has_formula;
    game->campaign.team = data->team;
    game->campaign.inventory = data->inventory;
    game->campaign.money = data->money;
    for (int i = 0; i < MAX_TEAM_SIZE; i++) {
        game->campaign.formulas[i] = data->formulas[i];
        game->campaign.boosted_move_indices[i] = data->boosted_move_indices[i];
    }

    game->run.active = data->run_active;
    game->run.elapsed = data->run_elapsed;
    game->run.damage_taken = data->run_damage;

    world_init(&game->world);
    World *world = &game->world;
    world->water = data->water;
    world->light = data->light;
    world->maintenance_key = data->maintenance_key;
    world->basement_visited = data->basement_visited;
    world->alarm = data->alarm;
    world->gate_unlocked = data->gate_unlocked;
    world->guardian_defeated = data->guardian_defeated;
    world->entrance_sign_read = data->entrance_sign_read;
    world->canal_note = data->canal_note;
    world->alarm_note = data->alarm_note;
    world->north_channel = data->north_channel;
    world->south_channel = data->south_channel;
    world->drain_open = data->drain_open;
    world->completed = data->completed;
    for (int i = 0; i < WORLD_NPC_COUNT; i++) {
        world->npc_introduced[i] = data->npc_introduced[i];
        world->npc_help_thanked[i] = data->npc_help_thanked[i];
    }
    world->logic_move_mask = data->logic_move_mask;
    world->relay_mask = data->relay_mask;
    world->relay_attempts = data->relay_attempts;
    world->relay_step = data->relay_step;

    game->logic_setup = (LogicSetupScreen){0};
    game->logic_setup.questions_seen_mask = data->questions_seen_mask;
    game->battle_screen = (BattleScreen){0};
    game->encounter = WORLD_ENCOUNTER_NONE;
    game->general_menu = (GeneralMenu){0};
    general_menu_init(&game->general_menu);

    player_init(&game->player, data->trainer, data->feet);
    game->player.facing = data->facing;
    world_place(world, data->location, data->feet);

    game->active_slot = slot;
    game->pending_slot = -1;
    change_screen(game, GAME_EXPLORATION);
}

bool game_can_save(const Game *game)
{
    if (!game) return false;
    /* Combates, diálogos, quizzes e o desfecho usam telas próprias. */
    if (game->screen != GAME_EXPLORATION || game->input_blocked) return false;
    if (!game->campaign.has_team) return false;
    if (game->world.dialogue_title || game->world.logic_quiz_open ||
        game->world.relay_panel_open || game->world.completed) return false;
    return true;
}

bool game_can_load(const Game *game)
{
    if (!game) return false;
    if (game->screen == GAME_SAVE_SELECT) return true;
    return game_can_save(game);
}

bool game_save_slot(Game *game, int slot)
{
    if (!game || slot < 0 || slot >= SAVE_SLOT_COUNT) return false;
    if (!game_can_save(game)) return false;
    SaveData data;
    capture_save(game, &data);
    if (!save_game_write(&game->saves, slot, &data)) return false;
    game->active_slot = slot;
    game->pending_slot = -1;
    save_store_refresh(&game->saves);
    return true;
}

bool game_load_slot(Game *game, int slot)
{
    if (!game || slot < 0 || slot >= SAVE_SLOT_COUNT) return false;
    if (!game_can_load(game)) return false;
    SaveData data;
    if (!save_game_read(&game->saves, slot, &data)) return false;
    apply_save(game, &data, slot);
    save_store_refresh(&game->saves);
    return true;
}

void game_begin_new_game(Game *game, int slot)
{
    if (!game) return;
    if (slot < 0 || slot >= SAVE_SLOT_COUNT) slot = 0;
    game->pending_slot = slot;
    game->active_slot = -1;
    game->campaign = (CampaignSession){0};
    for (int i = 0; i < MAX_TEAM_SIZE; i++) game->campaign.boosted_move_indices[i] = -1;
    game->run = (RunStats){0};
    game->logic_setup = (LogicSetupScreen){0};
    game->battle_screen = (BattleScreen){0};
    game->encounter = WORLD_ENCOUNTER_NONE;
    world_init(&game->world);
    intro_screen_init(&game->intro);
    name_entry_init(&game->name_entry);
    player_init(&game->player, TRAINER_MALE, world_spawn());
    world_snap_camera(&game->world, game->player.feet);
    general_menu_init(&game->general_menu);
    trainer_select_screen_init(&game->trainer_select);
    change_screen(game, GAME_TRAINER_SELECT);
}

static Team guardian_team(WorldEncounter encounter)
{
    Team team = {0};
    SpeciesId species = encounter == WORLD_ENCOUNTER_ALOE ? SPECIES_ALOE : SPECIES_SUNFLOWER;
    int level = species == SPECIES_ALOE ? ALOE_BOSS_LEVEL : SUNFLOWER_BOSS_LEVEL;
    Team_SelectSpecies(&team,0,species);
    Plant_SetLevel(&team.plants[0],level);
    team.plants[0].current_hp = team.plants[0].max_hp;
    return team;
}

static void start_encounter(Game *game, WorldEncounter encounter)
{
    Team team = {0};
    bool configured = game->campaign.has_team;
    if (configured) {
        team = game->campaign.team;
        Team_Restore(&team);
    } else {
        Team_SelectSpecies(&team, 0, SPECIES_CACTUS);
        Team_SelectSpecies(&team, 1, SPECIES_CLOVER);
    }

    BattleScreen *screen = &game->battle_screen;
    *screen = (BattleScreen){
        .scene = encounter == WORLD_ENCOUNTER_ALOE ? BATTLE_SCENE_DEPOT : BATTLE_SCENE_NURSERY,
        .setup_side = configured ? -1 : 0,
        .choosing_team = !configured,
        .animation_side = -1,
        .draft = {LOGIC_OWN_LOW_HP, LOGIC_ENEMY_STATUS, LOGIC_AND}
    };
    Battle_Init(&screen->battle, team, guardian_team(encounter));
    /* Babosa e Girassol são lutas de chefe. */
    screen->battle.experience_multiplier =
        encounter == WORLD_ENCOUNTER_ALOE || encounter == WORLD_ENCOUNTER_SUNFLOWER
            ? BOSS_EXPERIENCE_MULTIPLIER : 1.0f;
    LogicFormula initial_formula = {LOGIC_OWN_LOW_HP, LOGIC_ENEMY_STATUS, LOGIC_AND};
    for (int i = 0; i < team.count; i++) {
        screen->battle.formulas[0][i] = game->campaign.has_formula
            ? game->campaign.formulas[i] : initial_formula;
        if ((game->world.logic_move_mask & (1u << i)) && game->campaign.has_formula)
            screen->battle.boosted_move_indices[0][i] = game->campaign.boosted_move_indices[i];
    }
    game->encounter = encounter;
    change_screen(game, GAME_BATTLE);
}

static void remember_battle_team(Game *game)
{
    BattleScreen *screen = &game->battle_screen;
    if (screen->setup_side < 0) {
        game->run.damage_taken += screen->battle.damage_taken;
        screen->battle.damage_taken = 0;
        game->campaign.team = screen->battle.player_team;
        Team_Restore(&game->campaign.team);
        for (int i = 0; i < screen->battle.player_team.count; i++)
            game->campaign.formulas[i] = screen->battle.formulas[0][i];
        for (int i = 0; i < screen->battle.player_team.count; i++)
            game->campaign.boosted_move_indices[i] = screen->battle.boosted_move_indices[0][i];
        game->campaign.has_team = true;
        game->campaign.has_formula = false;
        for (int i = 0; i < screen->battle.player_team.count; i++)
            if (game->campaign.boosted_move_indices[i] >= 0) game->campaign.has_formula = true;
    }
}

/* Vitória contra uma equipe: usa o maior valor final entre as plantas derrotadas. */
static int battle_money_reward(const Team *enemy)
{
    int reward = 0;
    if (!enemy) return 0;
    int count = enemy->count > MAX_TEAM_SIZE ? MAX_TEAM_SIZE : enemy->count;
    for (int i = 0; i < count; i++) {
        int value = Plant_GetMoneyReward(&enemy->plants[i]);
        if (value > reward) reward = value;
    }
    return reward;
}

static void leave_encounter(Game *game)
{
    remember_battle_team(game);
    if (game->battle_screen.battle.state == BATTLE_STATE_PLAYER_WIN) {
        game->campaign.money += battle_money_reward(&game->battle_screen.battle.enemy_team);
        world_finish_encounter(&game->world, game->encounter);
    } else {
        player_init(&game->player, game->campaign.trainer, world_spawn());
        world_return_to_courtyard(&game->world, &game->player.feet);
    }
    game->encounter = WORLD_ENCOUNTER_NONE;
    change_screen(game, GAME_EXPLORATION);
}

/* Descarta somente a sessão; os recursos gráficos e de áudio continuam carregados. */
static void lose_campaign(Game *game)
{
    game->run = (RunStats){0};
    game->campaign = (CampaignSession){0};
    for (int i = 0; i < MAX_TEAM_SIZE; i++) game->campaign.boosted_move_indices[i] = -1;
    game->logic_setup = (LogicSetupScreen){0};
    game->battle_screen = (BattleScreen){0};
    game->encounter = WORLD_ENCOUNTER_NONE;
    world_init(&game->world);
    intro_screen_init(&game->intro);
    name_entry_init(&game->name_entry);
    player_init(&game->player,TRAINER_MALE,world_spawn());
    world_snap_camera(&game->world,game->player.feet);
    result_screen_begin(&game->result);
    game->result.campaign_lost = true;
    change_screen(game,GAME_DEFEAT);
}

void game_init(Game *game)
{
    *game = (Game){0};
    for (int i = 0; i < MAX_TEAM_SIZE; i++) game->campaign.boosted_move_indices[i] = -1;
    ui_theme_load(&game->ui);
    audio_init(&game->audio);
    srand((unsigned int)time(NULL));
    menu_screen_init(&game->menu);
    general_menu_init(&game->general_menu);
    save_select_screen_init(&game->save_select);
    save_store_init(&game->saves, PXP_SAVE_DIRECTORY);
#ifdef PXP_RESET_SAVES
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) save_game_remove(&game->saves, i);
    save_store_refresh(&game->saves);
#endif
    game->active_slot = -1;
    game->pending_slot = -1;
    player_assets_load(&game->player_assets);
    trainer_select_assets_load(&game->trainer_select_assets);
    intro_assets_load(&game->intro_assets);
    battle_screen_assets_load(&game->battle_assets);
    relay_ui_load(&game->relay_assets);
    world_init(&game->world);
    world_assets_load(&game->world_assets);
    trainer_select_screen_init(&game->trainer_select);
    name_entry_init(&game->name_entry);
    player_init(&game->player, TRAINER_MALE, world_spawn());
}

/* ESC abre o menu geral e Start ombros abrem a saída apenas fora de diálogos e submenus. */
static bool general_menu_allowed(const Game *game)
{
    if (game->screen == GAME_EXPLORATION)
        return !game->world.dialogue_title && !game->world.logic_quiz_open &&
               !game->world.relay_panel_open && !game->world.completed;
    if (game->screen == GAME_BATTLE) {
        const BattleScreen *screen = &game->battle_screen;
        const BattleState *battle = &screen->battle;
        if (screen->show_statuses) return false;
        bool forced = battle->state == BATTLE_STATE_REPLACEMENT && battle->current_turn == 0;
        bool ended = battle->state == BATTLE_STATE_PLAYER_WIN || battle->state == BATTLE_STATE_ENEMY_WIN;
        return !ended && (screen->setup_side >= 0 || screen->menu == BATTLE_MENU_ROOT || forced);
    }
    return false;
}

/* E no menu Time troca duas posições do time; apply_menu_reorder ajusta a liderança. */
static void swap_plant_order(Team *team, int a, int b)
{
    if (!team || a < 0 || b < 0 || a == b ||
        a >= team->count || b >= team->count || a >= MAX_TEAM_SIZE || b >= MAX_TEAM_SIZE)
        return;
    Plant temp = team->plants[a];
    team->plants[a] = team->plants[b];
    team->plants[b] = temp;
}

static void swap_formula_order(LogicFormula *formulas, int *moves, int a, int b)
{
    LogicFormula formula = formulas[a];
    formulas[a] = formulas[b];
    formulas[b] = formula;
    int move = moves[a];
    moves[a] = moves[b];
    moves[b] = move;
}

static void apply_menu_reorder(Game *game, Team *team, int from, int to)
{
    if (!team || from == to) return;
    int active = team->active_index;
    swap_plant_order(team, from, to);
    if (game->screen == GAME_BATTLE) {
        /* Em combate, reordenar a mochila não troca a planta em campo. */
        if (active == from) team->active_index = to;
        else if (active == to) team->active_index = from;
        swap_formula_order(game->battle_screen.battle.formulas[0],
                           game->battle_screen.battle.boosted_move_indices[0], from, to);
    } else {
        /* Fora de batalha, a ordem da lista define quem entra em campo. */
        team->active_index = 0;
        swap_formula_order(game->campaign.formulas,
                           game->campaign.boosted_move_indices, from, to);
    }
}

static Rectangle exit_confirm_button(int index)
{
    return (Rectangle){index == 0 ? 245 : 655,410,380,64};
}

/* O mundo e os temporizadores de combate ficam pausados enquanto o modal está aberto. */
static void update_exit_confirm(Game *game)
{
    float scale = fminf(GetRenderWidth()/1280.0f,GetRenderHeight()/720.0f);
    selection_ui_update_fonts(&game->trainer_select_assets.ui,scale);
    ui_pointer_update(&game->exit_confirm_pointer,!game->input_blocked);
    if (game->input_blocked) {
        if (!transition_input_down()) game->input_blocked = false;
        return;
    }
    int previous = game->exit_confirm_cursor;
    if (input_horizontal_pressed() || input_secondary_pressed() || ui_nav_left() || ui_nav_right() || ui_nav_up() || ui_nav_down() || IsKeyPressed(KEY_TAB))
        game->exit_confirm_cursor = 1-previous;
    Vector2 mouse = GetMousePosition(), motion = GetMouseDelta();
    int action = -1;
    for (int i = 0; i < 2; i++) {
        if (!CheckCollisionPointRec(mouse,exit_confirm_button(i))) continue;
        if (motion.x != 0 || motion.y != 0) game->exit_confirm_cursor = i;
        if (ui_pointer_clicked(&game->exit_confirm_pointer,exit_confirm_button(i))) action = i;
    }
    if (input_back_pressed()) action = 0;
    else if (input_confirm_pressed()) action = game->exit_confirm_cursor;
    if (previous != game->exit_confirm_cursor) audio_play(&game->audio,SFX_UI_MOVE);
    if (action < 0) return;
    game->exit_confirm_open = false;
    if (action == 1) {
        audio_play(&game->audio,SFX_UI_CONFIRM);
        game->run.active = false;
        change_screen(game,GAME_MENU);
    } else {
        audio_play(&game->audio,SFX_UI_BACK);
        game->input_blocked = true;
    }
}

static void draw_exit_confirm(const Game *game)
{
    const SelectionUiAssets *fonts = &game->trainer_select_assets.ui;
    const UiTheme *ui = &game->ui;
    DrawRectangle(0,0,1280,720,Fade((Color){12,25,17,255},0.80f));
    ui_botanical_panel(ui,(Rectangle){185,210,910,300});
    selection_ui_pixel_box(ui,fonts,"Sair da partida?",(Rectangle){225,242,830,52},36,SELECTION_INK);
    selection_ui_pixel_box(ui,fonts,"Você voltará ao menu principal.",
        (Rectangle){225,312,830,30},28,SELECTION_INK);
    selection_ui_pixel_box(ui,fonts,"O progresso não será salvo.",
        (Rectangle){225,354,830,30},28,(Color){143,66,42,255});
    for (int i = 0; i < 2; i++)
        selection_ui_button(ui,fonts,exit_confirm_button(i),
            i == 0 ? "Continuar jogando" : "Sair para o menu",game->exit_confirm_cursor == i,false,1);
    selection_ui_pixel_box(ui,fonts,input_gamepad_active()
        ? "D-pad: escolher ? A: confirmar ? B: continuar"
        : "Setas/WASD: escolher ? ENTER/Espa?o: confirmar ? ESC: continuar",
        (Rectangle){190,535,900,30},22,SELECTION_CREAM);
}

static void update_screens(Game *game)
{
    if (game->screen == GAME_MENU || game->screen == GAME_SAVE_SELECT ||
        game->screen == GAME_LEADERBOARD ||
        game->screen == GAME_TRAINER_SELECT || game->screen == GAME_NAME_ENTRY ||
        game->screen == GAME_BATTLE ||
        game->screen == GAME_ENDING || game->screen == GAME_DEFEAT ||
        (game->screen == GAME_EXPLORATION && (game->world.logic_quiz_open || game->world.relay_panel_open))) {
        float scale = fminf(GetRenderWidth() / 1280.0f, GetRenderHeight() / 720.0f);
        selection_ui_update_fonts(&game->trainer_select_assets.ui, scale);
    }
    if (game->screen == GAME_EXPLORATION) ui_theme_update(&game->ui, GetFrameTime());
    if (game->screen == GAME_NAME_ENTRY) {
        trainer_select_screen_update(&game->trainer_select, false, GetFrameTime());
        NameEntryAction action=name_entry_update(&game->name_entry, !game->input_blocked, GetFrameTime());
        if (action==NAME_ENTRY_BACK) name_entry_begin(&game->name_entry,false);
        else if (action==NAME_ENTRY_SELECTION) change_screen(game,GAME_TRAINER_SELECT);
        else if (action==NAME_ENTRY_CONFIRM && name_entry_confirm(&game->name_entry,game->campaign.player_name)) {
            game->campaign.trainer=game->trainer_select.selected;
            game->campaign.has_team=false;
            game->campaign.has_formula=false;
            game->campaign.team=(Team){0};
            Inventory_Init(&game->campaign.inventory);
            game->logic_setup = (LogicSetupScreen){0};
            for (int i = 0; i < MAX_TEAM_SIZE; i++) game->campaign.boosted_move_indices[i] = -1;
            game->run = (RunStats){0};
            intro_screen_init(&game->intro);
            world_init(&game->world);
            player_init(&game->player,game->campaign.trainer,world_spawn());
            world_snap_camera(&game->world, game->player.feet);
            change_screen(game,GAME_INTRO);
            game->run.active = true; /* A carta marca o início da medição. */
        }
        if (!transition_input_down()) game->input_blocked=false;
        return;
    }
    if (game->screen == GAME_INTRO) {
        float scale = fminf(GetRenderWidth() / 1280.0f, GetRenderHeight() / 720.0f);
        intro_assets_update_fonts(&game->intro_assets, scale);
        IntroAction action = intro_screen_update(&game->intro, !game->input_blocked, GetFrameTime());
        if (action == INTRO_BACK) {
            game->run.active = false;
            name_entry_begin(&game->name_entry, true);
            change_screen(game, GAME_NAME_ENTRY);
        } else if (action == INTRO_FINISH && intro_screen_team(&game->intro, &game->campaign.team)) {
            game->campaign.has_team = true;
            /* O primeiro save nasce quando nome e time já formam uma campanha retomável. */
            if (game->pending_slot >= 0) {
                game->active_slot = game->pending_slot;
                SaveData data;
                capture_save(game, &data);
                if (save_game_write(&game->saves, game->active_slot, &data))
                    save_store_refresh(&game->saves);
                else
                    game->active_slot = -1;
                game->pending_slot = -1;
            }
            change_screen(game, GAME_EXPLORATION);
        }
        if (!transition_input_down()) game->input_blocked = false;
        return;
    }
    if (game->input_blocked) {
        /* A seleção continua animando enquanto aguarda a soltura das entradas. */
        if (game->screen == GAME_MENU) menu_screen_update(&game->menu, false);
        if (game->screen == GAME_TRAINER_SELECT)
            trainer_select_screen_update(&game->trainer_select, false, GetFrameTime());
        if (!transition_input_down()) game->input_blocked = false;
        return;
    }
    if (game->screen == GAME_EXPLORATION && general_menu_allowed(game)) {
        bool open_save = IsKeyPressed(KEY_F2);
        bool open_load = IsKeyPressed(KEY_F3);
        if (open_save || open_load) {
            save_store_refresh(&game->saves);
            general_menu_open_page(&game->general_menu,
                                   open_save ? GENERAL_MENU_PAGE_SAVE : GENERAL_MENU_PAGE_LOAD);
            audio_play(&game->audio,SFX_UI_CONFIRM);
            return;
        }
    }
    if ((input_back_pressed() || IsKeyPressed(KEY_F1)) && general_menu_allowed(game)) {
        general_menu_open(&game->general_menu);
        audio_play(&game->audio,SFX_UI_CONFIRM);
        return;
    }
    bool shoulder_exit = game->screen == GAME_BATTLE && input_shoulders_pressed();
    if ((input_start_pressed() || shoulder_exit) && general_menu_allowed(game)) {
        game->exit_confirm_open = true;
        game->exit_confirm_cursor = 0;
        game->input_blocked = true;
        audio_play(&game->audio,SFX_UI_CONFIRM);
        return;
    }
    switch (game->screen) {
        case GAME_MENU: {
            MenuAction action = menu_screen_update(&game->menu, true);
            if (action == MENU_ACTION_EXIT) game->exit_requested = true;
            if (action == MENU_ACTION_CAMPAIGN) {
                save_store_refresh(&game->saves);
                if (save_store_has_any(&game->saves)) {
                    save_select_screen_begin(&game->save_select, &game->saves,
                                             SAVE_SELECT_MODE_LOAD);
                    change_screen(game, GAME_SAVE_SELECT);
                } else {
                    /* Sem saves, o 1º espaço é reservado e a abertura segue o fluxo antigo. */
                    game->pending_slot = save_store_first_empty(&game->saves);
                    leaderboard_screen_begin(&game->leaderboard);
                    change_screen(game, GAME_LEADERBOARD);
                }
            } else if (action == MENU_ACTION_NEW_GAME) {
                save_store_refresh(&game->saves);
                if (save_store_has_any(&game->saves)) {
                    save_select_screen_begin(&game->save_select, &game->saves,
                                             SAVE_SELECT_MODE_NEW);
                    change_screen(game, GAME_SAVE_SELECT);
                } else {
                    game_begin_new_game(game, save_store_first_empty(&game->saves));
                }
            } else if (action == MENU_ACTION_LEADERBOARD) {
                leaderboard_screen_begin(&game->leaderboard);
                change_screen(game, GAME_LEADERBOARD);
            }
            break;
        }
        case GAME_SAVE_SELECT: {
            SaveSelectAction action = save_select_screen_update(&game->save_select,
                                                                &game->saves, true);
            if (action == SAVE_SELECT_ACTION_BACK) {
                change_screen(game, GAME_MENU);
            } else if (action == SAVE_SELECT_ACTION_CONFIRM) {
                int slot = game->save_select.cursor;
                if (game->save_select.mode == SAVE_SELECT_MODE_LOAD) {
                    if (!game_load_slot(game, slot))
                        snprintf(game->save_select.message,
                                 sizeof game->save_select.message,
                                 "Não foi possível carregar o espaço %d.", slot + 1);
                } else {
                    game_begin_new_game(game, slot);
                }
            }
            break;
        }
        case GAME_LEADERBOARD: {
            LeaderboardScreenAction action = leaderboard_screen_update(&game->leaderboard, true, GetFrameTime());
            if (action == LEADERBOARD_SCREEN_PLAY) {
                if (game->pending_slot < 0)
                    game->pending_slot = save_store_first_empty(&game->saves);
                trainer_select_screen_init(&game->trainer_select);
                change_screen(game, GAME_TRAINER_SELECT);
            } else if (action == LEADERBOARD_SCREEN_BACK) {
                change_screen(game, GAME_MENU);
            }
            break;
        }
        case GAME_TRAINER_SELECT: {
            TrainerSelectAction action = trainer_select_screen_update(&game->trainer_select, true, GetFrameTime());
            if (action == TRAINER_SELECT_BACK) change_screen(game, GAME_MENU);
            else if (action == TRAINER_SELECT_CONFIRM) {
                name_entry_begin(&game->name_entry,true);
                change_screen(game, GAME_NAME_ENTRY);
            }
            break;
        }
        case GAME_EXPLORATION:
            if (IsKeyPressed(KEY_F8) || input_extra_pressed())
                game->world.detail_enabled = !game->world.detail_enabled;
            if (game->world.dialogue_title) {
                world_update_dialogue(&game->world, GetFrameTime());
            } else if (game->world.logic_quiz_open) {
                if (logic_setup_update(&game->logic_setup,&game->campaign.team,&game->world.logic_move_mask,
                    game->campaign.formulas,game->campaign.boosted_move_indices)) game->world.logic_quiz_open = false;
                game->campaign.has_formula = false;
                for (int i = 0; i < game->campaign.team.count; i++)
                    if (game->campaign.boosted_move_indices[i] >= 0) game->campaign.has_formula = true;
            } else if (game->world.relay_panel_open) {
                world_update_relay_panel(&game->world, game->campaign.player_name);
            } else if (game->world.completed) {
                finish_run(game); /* Encerra antes da tela de conclusão. */
                result_screen_begin(&game->result);
                change_screen(game, GAME_ENDING);
            } else {
                float dt = GetFrameTime();
                player_update(&game->player, &game->world, dt);
                world_follow_camera(&game->world, game->player.feet, dt);
                if (input_interact_pressed()) {
                    WorldEncounter encounter = world_interact(&game->world, &game->player.feet, game->campaign.player_name);
                    if (game->world.logic_quiz_open)
                        logic_setup_begin(&game->logic_setup,&game->campaign.team,game->campaign.formulas,
                            game->campaign.boosted_move_indices);
                    if (game->world.logic_quiz_open || game->world.relay_panel_open || game->world.dialogue_title)
                        game->player.moving = false;
                    if (encounter != WORLD_ENCOUNTER_NONE) start_encounter(game, encounter);
                }
            }
            break;
        case GAME_BATTLE: {
            if (game->battle_screen.setup_side < 0 &&
                game->battle_screen.battle.state == BATTLE_STATE_ENEMY_WIN && !game->battle_screen.fx.active &&
                game->battle_screen.pending_action == BATTLE_PENDING_NONE) {
                result_screen_begin(&game->result);
                change_screen(game, GAME_DEFEAT);
                break;
            }
            BattleScreenAction action = battle_screen_update(&game->battle_screen, GetFrameTime());
            if (action == BATTLE_SCREEN_TEAM_READY) {
                game->battle_screen.setup_side = -1;
                game->battle_screen.battle.enemy_team = guardian_team(game->encounter);
            }
            if (action == BATTLE_SCREEN_RETURN) {
                /* ESC durante a animação final não pode contornar a derrota. */
                if (game->battle_screen.battle.state == BATTLE_STATE_ENEMY_WIN) {
                    result_screen_begin(&game->result);
                    change_screen(game,GAME_DEFEAT);
                } else leave_encounter(game);
            }
            break;
        }
        case GAME_ENDING:
        case GAME_DEFEAT: {
            game->result.defeat = game->screen == GAME_DEFEAT;
            ResultAction action = result_screen_update(&game->result,true,GetFrameTime());
            if (game->screen == GAME_DEFEAT) {
                if (game->result.campaign_lost) {
                    if (action == RESULT_PRIMARY) {
                        leaderboard_screen_begin(&game->leaderboard);
                        change_screen(game,GAME_LEADERBOARD);
                    } else if (action == RESULT_SECONDARY) change_screen(game,GAME_MENU);
                } else if (action == RESULT_CORRECT) {
                    WorldEncounter encounter = game->encounter;
                    remember_battle_team(game);
                    start_encounter(game,encounter);
                } else if (action == RESULT_WRONG || action == RESULT_SECONDARY) lose_campaign(game);
                else if (action == RESULT_PRIMARY) {
                    result_screen_begin_quiz(&game->result,&game->logic_setup.questions_seen_mask);
                    game->input_blocked = true;
                }
            } else if (action == RESULT_PRIMARY) {
                leaderboard_screen_begin(&game->leaderboard);
                change_screen(game,GAME_LEADERBOARD);
            } else if (action == RESULT_SECONDARY) change_screen(game,GAME_MENU);
            break;
        }
        case GAME_INTRO:
        case GAME_NAME_ENTRY: break; /* Atualizadas acima para manter os relógios contínuos. */
    }
}

/* Compara o estado antes e depois das telas para escolher sons sem alterar regras. */
void game_update(Game *game)
{
    input_map_begin_frame(GetFrameTime());
    if (game->general_menu.open) {
        GameAudioSnapshot before = game_audio_capture(game);
        Team *menu_team = game->screen == GAME_BATTLE
            ? &game->battle_screen.battle.player_team : &game->campaign.team;
        bool can_save = game_can_save(game);
        bool can_load = game_can_load(game);
        GeneralMenuAction action = general_menu_update(&game->general_menu, !game->input_blocked,
                                                       menu_team, &game->campaign.inventory,
                                                       &game->saves, can_save, can_load);
        int reorder_from = -1;
        int reorder_to = -1;
        if (general_menu_take_reorder(&game->general_menu, &reorder_from, &reorder_to))
            apply_menu_reorder(game, menu_team, reorder_from, reorder_to);
        if (action == GENERAL_MENU_ACTION_CLOSE) audio_play(&game->audio,SFX_UI_BACK);
        else if (action == GENERAL_MENU_ACTION_EXIT_TO_MENU) {
            game->run.active = false;
            change_screen(game,GAME_MENU);
        } else if (action == GENERAL_MENU_ACTION_EXIT_GAME) {
            audio_play(&game->audio,SFX_UI_BACK);
            game->exit_requested = true;
        } else if (action == GENERAL_MENU_ACTION_SAVE) {
            int slot = game->general_menu.requested_slot;
            game->general_menu.requested_slot = -1;
            if (slot >= 0 && slot < SAVE_SLOT_COUNT) {
                if (game_save_slot(game, slot)) {
                    audio_play(&game->audio,SFX_UI_CONFIRM);
                    snprintf(game->general_menu.message,
                             sizeof game->general_menu.message,
                             "Progresso salvo no espaço %d.", slot + 1);
                } else {
                    audio_play(&game->audio,SFX_UI_BACK);
                    snprintf(game->general_menu.message,
                             sizeof game->general_menu.message,
                             "Não foi possível salvar agora.");
                }
            }
        } else if (action == GENERAL_MENU_ACTION_LOAD) {
            int slot = game->general_menu.requested_slot;
            game->general_menu.requested_slot = -1;
            if (slot >= 0 && slot < SAVE_SLOT_COUNT) {
                if (game_load_slot(game, slot)) {
                    audio_play(&game->audio,SFX_UI_CONFIRM);
                } else {
                    audio_play(&game->audio,SFX_UI_BACK);
                    snprintf(game->general_menu.message,
                             sizeof game->general_menu.message,
                             "Não foi possível carregar o espaço %d.", slot + 1);
                }
            }
        }
        game_audio_react(game, &before);
        return;
    }
    GameAudioSnapshot before = game_audio_capture(game);
    update_run_clock(game);
    /* O bloqueio de transição também protege os botões das telas de resultado. */
    if (game->input_blocked && (game->screen == GAME_ENDING || game->screen == GAME_DEFEAT))
        result_screen_update(&game->result,false,GetFrameTime());
    if (game->exit_confirm_open) update_exit_confirm(game);
    else update_screens(game);
    game_audio_react(game, &before);
}

void game_draw(const Game *game)
{
    const UiTheme *ui = &game->ui;
    switch (game->screen) {
        case GAME_ENDING:
        case GAME_DEFEAT:
            result_screen_draw(ui,&game->trainer_select_assets.ui,&game->trainer_select_assets.background,
                &game->intro_assets,&game->result,
                game->screen == GAME_DEFEAT ? &game->battle_screen.battle.player_team : &game->campaign.team,
                game->campaign.player_name,game->screen == GAME_DEFEAT,
                game->encounter == WORLD_ENCOUNTER_ALOE ? "Depósito" : "Viveiro",
                game->campaign.money);
            break;
        case GAME_MENU: menu_screen_draw(ui, &game->menu, &game->trainer_select_assets.ui); break;
        case GAME_SAVE_SELECT:
            save_select_screen_draw(ui, &game->save_select, &game->saves);
            break;
        case GAME_LEADERBOARD:
            leaderboard_screen_draw(ui, &game->trainer_select_assets.ui,
                                    &game->trainer_select_assets.background, &game->leaderboard);
            break;
        case GAME_BATTLE:
            battle_screen_draw(ui, &game->battle_screen, &game->battle_assets, &game->trainer_select_assets.ui,
                                game->intro_assets.plants, game->intro_assets.sources);
            break;
        case GAME_TRAINER_SELECT:
            trainer_select_screen_draw(ui, &game->trainer_select, &game->trainer_select_assets);
            break;
        case GAME_NAME_ENTRY:
            name_entry_draw(ui, &game->name_entry,&game->trainer_select,&game->trainer_select_assets);
            break;
        case GAME_INTRO:
            intro_screen_draw(ui, &game->intro, &game->trainer_select_assets,
                              &game->intro_assets, game->campaign.player_name);
            break;
        case GAME_EXPLORATION: {
            ClearBackground(BLACK);
            Camera2D camera = world_camera(&game->world);
            BeginMode2D(camera);
            world_draw(ui, &game->world, &game->world_assets);
            world_draw_npcs(&game->world, &game->world_assets, game->player.feet, camera, false);
            player_draw(ui, &game->player, &game->player_assets, camera);
            world_draw_interior_foreground(&game->world, &game->world_assets,
                                           game->player.feet);
            world_draw_tree_canopy(&game->world, &game->world_assets, game->player.feet);
            world_draw_npcs(&game->world, &game->world_assets, game->player.feet, camera, true);
            EndMode2D();
            world_draw_interface(ui, &game->world, game->player.feet);
            if (game->world.relay_panel_open)
                relay_ui_draw(ui,&game->trainer_select_assets.ui,&game->relay_assets,&game->world);
            if (game->world.logic_quiz_open)
                logic_setup_draw(ui,&game->trainer_select_assets.ui,&game->intro_assets,
                    &game->logic_setup,&game->campaign.team,game->world.logic_move_mask);
            break;
        }
    }
    if (game->general_menu.open) {
        const Team *menu_team = game->screen == GAME_BATTLE
            ? &game->battle_screen.battle.player_team : &game->campaign.team;
        general_menu_draw(ui, &game->general_menu, menu_team, &game->campaign.inventory,
                          &game->saves, game_can_save(game), game_can_load(game),
                          game->campaign.money);
    }
    if (game->exit_confirm_open) draw_exit_confirm(game);
}

void game_shutdown(Game *game)
{
    audio_shutdown(&game->audio);
    ui_theme_unload(&game->ui);
    world_assets_unload(&game->world_assets);
    player_assets_unload(&game->player_assets);
    trainer_select_assets_unload(&game->trainer_select_assets);
    intro_assets_unload(&game->intro_assets);
    battle_screen_assets_unload(&game->battle_assets);
    relay_ui_unload(&game->relay_assets);
    menu_screen_shutdown(&game->menu);
}
