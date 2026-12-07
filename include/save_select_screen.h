/* Escolhe um dos três espaços de salvamento na tela inicial. */
#ifndef SAVE_SELECT_SCREEN_H
#define SAVE_SELECT_SCREEN_H

#include <stdbool.h>
#include "raylib.h"
#include "save_game.h"
#include "ui_input.h"
#include "ui_theme.h"

typedef enum {
    SAVE_SELECT_MODE_LOAD,  /* Só espaços ocupados podem ser confirmados. */
    SAVE_SELECT_MODE_NEW    /* Qualquer espaço inicia uma nova campanha. */
} SaveSelectMode;

typedef enum {
    SAVE_SELECT_ACTION_NONE,
    SAVE_SELECT_ACTION_BACK,
    SAVE_SELECT_ACTION_CONFIRM
} SaveSelectAction;

typedef struct {
    SaveSelectMode mode;
    int cursor;
    UiPointer pointer;
    char message[160];
} SaveSelectScreen;

void save_select_screen_init(SaveSelectScreen *screen);
void save_select_screen_begin(SaveSelectScreen *screen, const SaveStore *store,
                              SaveSelectMode mode);
SaveSelectAction save_select_screen_update(SaveSelectScreen *screen,
                                           const SaveStore *store,
                                           bool accept_input);
void save_select_screen_draw(const UiTheme *ui, const SaveSelectScreen *screen,
                             const SaveStore *store);

/* Limites expostos para testes de mouse e futuras trocas de arte. */
Rectangle save_select_slot_bounds(int index);
Rectangle save_select_back_bounds(void);

#endif /* SAVE_SELECT_SCREEN_H */
