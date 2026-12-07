/* Verifica abertura, navegação, páginas e saídas do menu geral com entrada real. */
#include "game.h"
#include "general_menu.h"
#include "plant_data.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static void event(unsigned int type, int value, int second)
{
    PlayAutomationEvent((AutomationEvent){.type = type, .params = {value, second, 0, 0}});
}

static void tick(Game *game)
{
    game_update(game);
    BeginDrawing();
    game_draw(game);
    EndDrawing();
}

static void key(Game *game, int code)
{
    event(2, code, 0); tick(game);
    event(1, code, 0); tick(game);
    tick(game);
}

static void click(Game *game, int x, int y)
{
    event(7, x, y); event(6, 0, 0); tick(game);
    event(5, 0, 0); tick(game);
    tick(game);
}

/* Mantém a exploração disponível sem depender do prólogo completo. */
static void enter_exploration(Game *game)
{
    game->screen = GAME_EXPLORATION;
    game->world.completed = false;
    game->world.dialogue_title = NULL;
    game->world.logic_quiz_open = false;
    game->world.relay_panel_open = false;
    game->input_blocked = false;
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280, 720, "Verificação do menu geral");
    assert(IsWindowReady());
    SetExitKey(KEY_NULL);
    SetTargetFPS(120);
    Game game;
    game_init(&game);
    enter_exploration(&game);
    game.campaign.team = (Team){0};
    Team_SelectSpecies(&game.campaign.team, 0, SPECIES_CACTUS);
    Team_SelectSpecies(&game.campaign.team, 1, SPECIES_SUNFLOWER);
    game.campaign.team.active_index = 0;
    game.campaign.has_team = true;
    Inventory_Init(&game.campaign.inventory);
    assert(game.campaign.inventory.count == 0);
    game.campaign.formulas[0].left = LOGIC_OWN_LOW_HP;
    game.campaign.formulas[1].left = LOGIC_ENEMY_STATUS;
    game.campaign.boosted_move_indices[0] = 0;
    game.campaign.boosted_move_indices[1] = 2;
    /* Deixa a segunda planta ferida para o item curativo ter um alvo válido. */
    game.campaign.team.plants[1].current_hp = game.campaign.team.plants[1].max_hp - 50;
    /* Estaciona o mouse fora da lista para o foco inicial ficar no topo. */
    event(7, 4, 4);
    tick(&game);
    tick(&game);

    /* ESC abre o menu e pausa o relógio da partida. */
    game.run.active = true;
    game.run.elapsed = 5.0;
    double paused = game.run.elapsed;
    key(&game, KEY_ESCAPE);
    assert(game.general_menu.open && game.general_menu.page == GENERAL_MENU_PAGE_MAIN);
    assert(game.general_menu.cursor == 0);
    paused = game.run.elapsed;
    for (int i = 0; i < 10; i++) tick(&game);
    assert(game.run.elapsed == paused);

    /* Teclado percorre a lista, inclusive voltando do primeiro para o último. */
    key(&game, KEY_DOWN);
    assert(game.general_menu.cursor == 1);
    key(&game, KEY_UP);
    assert(game.general_menu.cursor == 0);
    key(&game, KEY_UP);
    assert(game.general_menu.cursor == GENERAL_MENU_OPTION_COUNT - 1);

    /* Cada opção abre uma página própria e o ESC volta ao menu principal. */
    int pages[] = {GENERAL_MENU_PAGE_TEAM, GENERAL_MENU_PAGE_ITEMS,
                   GENERAL_MENU_PAGE_OPTIONS, GENERAL_MENU_PAGE_SAVE};
    for (int i = 0; i < 4; i++) {
        game.general_menu.cursor = i;
        key(&game, KEY_ENTER);
        assert((int)game.general_menu.page == pages[i]);
        key(&game, KEY_ESCAPE);
        assert(game.general_menu.open && game.general_menu.page == GENERAL_MENU_PAGE_MAIN);
    }

    /* O mouse também foca e confirma uma opção. */
    Rectangle options = general_menu_option_bounds(GENERAL_MENU_OPTIONS);
    click(&game, (int)(options.x + options.width * 0.5f), (int)(options.y + options.height * 0.5f));
    assert(game.general_menu.cursor == GENERAL_MENU_OPTIONS);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_OPTIONS);
    click(&game, 840, 620); /* Botão Voltar. */
    assert(game.general_menu.page == GENERAL_MENU_PAGE_MAIN);

    /* Itens encaminham itens de planta para a seleção no Time. */
    Inventory_Add(&game.campaign.inventory, ITEM_HEAL_SAP, 3);
    Inventory_Add(&game.campaign.inventory, ITEM_CURE_HERB, 2);
    Inventory_Add(&game.campaign.inventory, ITEM_REVIVE_BUD, 1);
    Inventory_Add(&game.campaign.inventory, ITEM_ATTACK_TONIC, 1);
    Inventory_Add(&game.campaign.inventory, ITEM_KEY_SEED, 1);
    game.general_menu.cursor = GENERAL_MENU_ITEMS;
    key(&game, KEY_ENTER);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_ITEMS);
    int heal_before = Inventory_Count(&game.campaign.inventory, ITEM_HEAL_SAP);
    assert(heal_before > 0);
    key(&game, KEY_ENTER); /* Seiva Curativa no topo da mochila. */
    assert(game.general_menu.page == GENERAL_MENU_PAGE_TEAM);
    assert(game.general_menu.pending_item == ITEM_HEAL_SAP);
    assert(game.general_menu.page_cursor == 1); /* Primeira planta que aceita o item. */
    int damaged = game.campaign.team.plants[1].current_hp;
    key(&game, KEY_ENTER); /* Aplica na planta selecionada. */
    assert(game.general_menu.page == GENERAL_MENU_PAGE_ITEMS);
    assert(game.general_menu.pending_item == -1);
    assert(game.campaign.team.plants[1].current_hp > damaged);
    assert(Inventory_Count(&game.campaign.inventory, ITEM_HEAL_SAP) == heal_before - 1);
    key(&game, KEY_ESCAPE); /* Volta ao menu principal. */
    assert(game.general_menu.page == GENERAL_MENU_PAGE_MAIN);

    /* Time lista as plantas, abre detalhes e retorna à lista. */
    game.general_menu.cursor = GENERAL_MENU_TEAM;
    key(&game, KEY_ENTER);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_TEAM);
    key(&game, KEY_ENTER);
    assert(game.general_menu.detail_index == 0);
    key(&game, KEY_ESCAPE);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_TEAM && game.general_menu.detail_index == -1);

    /* E sobe a planta selecionada; a primeira da nova ordem assume o campo. */
    assert(game.campaign.team.plants[0].id == SPECIES_CACTUS);
    assert(game.campaign.team.plants[1].id == SPECIES_SUNFLOWER);
    assert(game.campaign.team.active_index == 0);
    game.general_menu.page_cursor = 1;
    key(&game, KEY_E);
    assert(game.general_menu.page_cursor == 0);
    assert(game.campaign.team.plants[0].id == SPECIES_SUNFLOWER);
    assert(game.campaign.team.plants[1].id == SPECIES_CACTUS);
    assert(game.campaign.team.active_index == 0); /* Primeira da lista fica em campo. */
    assert(game.campaign.formulas[0].left == LOGIC_ENEMY_STATUS);
    assert(game.campaign.formulas[1].left == LOGIC_OWN_LOW_HP);
    assert(game.campaign.boosted_move_indices[0] == 2);
    assert(game.campaign.boosted_move_indices[1] == 0);
    key(&game, KEY_E); /* No topo não há para onde subir. */
    assert(game.general_menu.page_cursor == 0);
    assert(game.campaign.team.plants[0].id == SPECIES_SUNFLOWER);
    assert(game.campaign.team.active_index == 0);

    key(&game, KEY_ESCAPE);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_MAIN);

    /* Itens sem uso válido permanecem na lista e exibem uma mensagem. */
    game.general_menu.cursor = GENERAL_MENU_ITEMS;
    key(&game, KEY_ENTER);
    for (int i = 0; i < 4; i++) key(&game, KEY_DOWN); /* Semente Antiga. */
    assert(game.general_menu.page_cursor == 4);
    key(&game, KEY_ENTER);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_ITEMS);
    assert(game.general_menu.pending_item == -1);
    assert(game.general_menu.message[0] != '\0');
    key(&game, KEY_ESCAPE);
    assert(game.general_menu.page == GENERAL_MENU_PAGE_MAIN);

    /* ESC fecha o menu sem abrir a confirmação antiga de saída. */
    key(&game, KEY_ESCAPE);
    assert(!game.general_menu.open && !game.exit_confirm_open);
    assert(game.screen == GAME_EXPLORATION);

    /* Sair para o menu encerra a sessão e volta à tela inicial. */
    key(&game, KEY_ESCAPE);
    game.general_menu.cursor = GENERAL_MENU_EXIT_TO_MENU;
    key(&game, KEY_ENTER);
    assert(!game.general_menu.open && !game.run.active && game.screen == GAME_MENU);

    /* Sair do jogo apenas sinaliza o encerramento ao laço principal. */
    enter_exploration(&game);
    key(&game, KEY_ESCAPE);
    game.general_menu.cursor = GENERAL_MENU_EXIT_GAME;
    key(&game, KEY_ENTER);
    assert(!game.general_menu.open && game.exit_requested);

    game_shutdown(&game);
    CloseWindow();
    puts("Menu geral: abertura, pausa, navegação, itens, time, reordenação e saídas verificados.");
    return 0;
}
