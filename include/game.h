/*
 * game.h
 * Define o estado geral do jogo e declara as funções
 * de inicialização, atualização, desenho e encerramento.
 */

#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include "menu_screen.h"
#include "trainer_select_screen.h"
#include "name_entry_screen.h"
#include "battle_screen.h"
#include "game_view.h"
#include "ui_theme.h"
#include "intro_screen.h"
#include "logic_setup_screen.h"
#include "item.h"
#include "general_menu.h"
#include "relay_ui.h"
#include "audio.h"
#include "result_screen.h"
#include "leaderboard_screen.h"
#include "save_game.h"
#include "save_select_screen.h"

#define GAME_TARGET_FPS 60
#define GAME_TITLE "Plants x Plants"

typedef enum {
    GAME_MENU, GAME_SAVE_SELECT, GAME_LEADERBOARD, GAME_TRAINER_SELECT,
    GAME_NAME_ENTRY, GAME_EXPLORATION, GAME_BATTLE, GAME_INTRO,
    GAME_ENDING, GAME_DEFEAT
} GameScreen;

/* Sessão de campanha somente em memória; o rascunho permanece na tela de nome. */
typedef struct {
    Trainer trainer;
    char player_name[PLAYER_NAME_CAPACITY];
    bool has_team;
    bool has_formula;
    Team team;
    Inventory inventory;
    LogicFormula formulas[MAX_TEAM_SIZE];
    int boosted_move_indices[MAX_TEAM_SIZE];
    int money; /* Dinheiro acumulado nas vitórias da campanha. */
} CampaignSession;

/* Medição da partida: cronômetro da carta ao desfecho e dano acumulado. */
typedef struct {
    bool active;
    double elapsed;
    long long damage_taken;
} RunStats;

/* Estado e recursos compartilhados entre as telas. */
typedef struct {
    bool exit_requested;
    UiTheme ui;
    MenuScreen menu;
    LeaderboardScreen leaderboard;
    GameScreen screen;
    bool input_blocked;
    bool exit_confirm_open;
    int exit_confirm_cursor;
    UiPointer exit_confirm_pointer;
    RunStats run;
    PlayerAssets player_assets;
    TrainerSelectAssets trainer_select_assets;
    TrainerSelectScreen trainer_select;
    NameEntryScreen name_entry;
    IntroScreen intro;
    IntroAssets intro_assets;
    CampaignSession campaign;
    LogicSetupScreen logic_setup;
    GeneralMenu general_menu;
    SaveSelectScreen save_select;
    SaveStore saves;
    int active_slot;   /* Espaço do progresso atual; -1 antes de iniciar. */
    int pending_slot;  /* Espaço reservado para a nova campanha. */
    WorldEncounter encounter;
    BattleScreen battle_screen;
    BattleScreenAssets battle_assets;
    Player player;
    World world;
    WorldAssets world_assets;
    RelayUiAssets relay_assets;
    GameAudio audio;
    ResultScreen result;
} Game;

void game_init(Game *game);
void game_update(Game *game);
void game_draw(const Game *game);
void game_shutdown(Game *game);

/* Salvamento: a captura é recusada fora da exploração livre. */
bool game_can_save(const Game *game);
bool game_can_load(const Game *game);
bool game_save_slot(Game *game, int slot);
bool game_load_slot(Game *game, int slot);
void game_begin_new_game(Game *game, int slot);

#endif /* GAME_H */
