/* Estrutura do menu geral de pausa aberto pelo ESC, sem regras de combate. */
#ifndef GENERAL_MENU_H
#define GENERAL_MENU_H

#include <stdbool.h>
#include "raylib.h"
#include "ui_theme.h"
#include "ui_input.h"
#include "item.h"
#include "save_game.h"

typedef enum {
    GENERAL_MENU_TEAM,
    GENERAL_MENU_ITEMS,
    GENERAL_MENU_OPTIONS,
    GENERAL_MENU_SAVE,
    GENERAL_MENU_EXIT_TO_MENU,
    GENERAL_MENU_EXIT_GAME,
    GENERAL_MENU_OPTION_COUNT
} GeneralMenuOption;

typedef enum {
    GENERAL_MENU_PAGE_MAIN,
    GENERAL_MENU_PAGE_TEAM,
    GENERAL_MENU_PAGE_ITEMS,
    GENERAL_MENU_PAGE_OPTIONS,
    GENERAL_MENU_PAGE_SAVE,
    GENERAL_MENU_PAGE_LOAD
} GeneralMenuPage;

typedef enum {
    GENERAL_MENU_ACTION_NONE,
    GENERAL_MENU_ACTION_CLOSE,
    GENERAL_MENU_ACTION_EXIT_TO_MENU,
    GENERAL_MENU_ACTION_EXIT_GAME,
    GENERAL_MENU_ACTION_SAVE,
    GENERAL_MENU_ACTION_LOAD
} GeneralMenuAction;

typedef struct {
    bool open;
    int cursor;
    GeneralMenuPage page;
    UiPointer pointer;
    int page_cursor;
    int scroll;
    int detail_index;   /* -1 mostra a lista; caso contrário, detalhes da planta. */
    int pending_item;   /* -1 sem item aguardando planta; caso contrário, ItemId. */
    int reorder_from;   /* Pedido de troca de posição no time; -1 quando inativo. */
    int reorder_to;
    int requested_slot; /* Espaço escolhido em Salvar/Carregar; -1 quando inativo. */
    char message[160];
} GeneralMenu;

void general_menu_init(GeneralMenu *menu);
void general_menu_open(GeneralMenu *menu);
void general_menu_open_page(GeneralMenu *menu, GeneralMenuPage page);
GeneralMenuAction general_menu_update(GeneralMenu *menu, bool accept_input,
                                      Team *team, Inventory *inventory,
                                      const SaveStore *saves, bool can_save, bool can_load);
void general_menu_draw(const UiTheme *ui, const GeneralMenu *menu,
                       const Team *team, const Inventory *inventory,
                       const SaveStore *saves, bool can_save, bool can_load,
                       int money);

/* Retira um pedido de reordenação gerado por E; o coordenador aplica a troca. */
bool general_menu_take_reorder(GeneralMenu *menu, int *from, int *to);

/* Limites expostos para trocar os desenhos provisórios por sprites depois. */
Rectangle general_menu_option_bounds(int index);
Rectangle general_menu_option_icon_bounds(int index);

#endif /* GENERAL_MENU_H */
