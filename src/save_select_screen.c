/* Desenha a escolha de saves da tela inicial e devolve a ação confirmada. */
#include "save_select_screen.h"
#include "game_view.h"
#include "input_map.h"

#include <stdio.h>
#include <string.h>

static const Color select_ink = {24, 52, 30, 255};
static const Color select_cream = {253, 245, 216, 255};
static const Color select_orange = {190, 93, 28, 255};
static const Color select_green = {53, 76, 43, 255};
static const Color select_row = {231, 222, 193, 255};
static const Color select_row_focus = {255, 246, 214, 255};

static const Rectangle select_panel = {250, 80, 780, 560};

static const char *location_label(WorldLocation location)
{
    switch (location) {
        case WORLD_EXTERIOR: return "Jardim externo";
        case WORLD_MAINTENANCE: return "Casa de manutenção";
        case WORLD_DEPOT: return "Depósito";
        case WORLD_BASEMENT: return "Subsolo";
        case WORLD_NURSERY: return "Viveiro";
        case WORLD_BRIDGE_CONTROL: return "Controle da ponte";
        default: return "Local desconhecido";
    }
}

static void format_elapsed(double elapsed, char *output, size_t capacity)
{
    if (elapsed < 0) elapsed = 0;
    int total = (int)(elapsed + 0.5);
    snprintf(output, capacity, "%d:%02d", total / 60, total % 60);
}

Rectangle save_select_slot_bounds(int index)
{
    return (Rectangle){300, 196 + index * 108, 680, 96};
}

Rectangle save_select_back_bounds(void)
{
    return (Rectangle){520, 566, 240, 52};
}

void save_select_screen_init(SaveSelectScreen *screen)
{
    *screen = (SaveSelectScreen){0};
}

void save_select_screen_begin(SaveSelectScreen *screen, const SaveStore *store,
                              SaveSelectMode mode)
{
    *screen = (SaveSelectScreen){.mode = mode};
    if (!store) return;
    if (mode == SAVE_SELECT_MODE_NEW) {
        screen->cursor = save_store_first_empty(store);
        return;
    }
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
        if (!store->slots[i].occupied) continue;
        screen->cursor = i;
        break;
    }
}

static void move_cursor(SaveSelectScreen *screen, bool up, bool down)
{
    if (up && !down) screen->cursor = (screen->cursor + SAVE_SLOT_COUNT - 1) % SAVE_SLOT_COUNT;
    if (down && !up) screen->cursor = (screen->cursor + 1) % SAVE_SLOT_COUNT;
}

SaveSelectAction save_select_screen_update(SaveSelectScreen *screen,
                                           const SaveStore *store,
                                           bool accept_input)
{
    if (!screen || !store) return SAVE_SELECT_ACTION_NONE;
    ui_pointer_update(&screen->pointer, accept_input);
    if (!accept_input) return SAVE_SELECT_ACTION_NONE;

    if (screen->cursor < 0) screen->cursor = 0;
    if (screen->cursor >= SAVE_SLOT_COUNT) screen->cursor = SAVE_SLOT_COUNT - 1;

    if (input_back_pressed() || ui_pointer_clicked(&screen->pointer, save_select_back_bounds()))
        return SAVE_SELECT_ACTION_BACK;

    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    move_cursor(screen, up, down);

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
        Rectangle bounds = save_select_slot_bounds(i);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) screen->cursor = i;
    }

    bool confirmed = input_confirm_pressed();
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
        if (!ui_pointer_clicked(&screen->pointer, save_select_slot_bounds(i))) continue;
        screen->cursor = i;
        confirmed = true;
    }
    if (!confirmed) return SAVE_SELECT_ACTION_NONE;

    if (screen->mode == SAVE_SELECT_MODE_LOAD && !store->slots[screen->cursor].occupied) {
        snprintf(screen->message, sizeof screen->message,
                 "O espaço %d está vazio. Escolha um save existente.", screen->cursor + 1);
        return SAVE_SELECT_ACTION_NONE;
    }
    screen->message[0] = '\0';
    return SAVE_SELECT_ACTION_CONFIRM;
}

static void draw_slot(const UiTheme *ui, const SaveSelectScreen *screen,
                      const SaveStore *store, int index)
{
    Rectangle row = save_select_slot_bounds(index);
    bool focused = screen->cursor == index;
    bool occupied = store->slots[index].occupied;
    bool load_mode = screen->mode == SAVE_SELECT_MODE_LOAD;
    const SaveSlotInfo *info = &store->slots[index];

    DrawRectangleRounded(row, 0.14f, 5, focused ? select_row_focus : select_row);
    if (focused) {
        DrawRectangleRoundedLinesEx(row, 0.14f, 5, 3,
                                    load_mode && !occupied ? select_green : select_orange);
        DrawRectangleRec((Rectangle){row.x, row.y + 14, 5, row.height - 28}, select_orange);
    }

    char title[32];
    snprintf(title, sizeof title, "Espaço %d", index + 1);
    ui_text_bold(ui, title, (int)row.x + 18, (int)row.y + 10, 22, select_ink);

    if (!occupied) {
        ui_text(ui, load_mode ? "Vazio — nenhum progresso para carregar."
                              : "Vazio — pronto para uma nova campanha.",
                (int)row.x + 18, (int)row.y + 48, 18, Fade(select_ink, 0.62f));
        return;
    }

    const char *name = info->player_name[0] ? info->player_name : "Treinador sem nome";
    ui_text_bold(ui, name, (int)row.x + 150, (int)row.y + 10, 22, select_ink);

    char elapsed[24];
    format_elapsed(info->elapsed, elapsed, sizeof elapsed);
    char details[160];
    snprintf(details, sizeof details, "%s  •  %d planta%s  •  %d item%s  •  %s",
             location_label(info->location), info->team_count,
             info->team_count == 1 ? "" : "s", info->item_count,
             info->item_count == 1 ? "" : "s", elapsed);
    ui_text(ui, details, (int)row.x + 18, (int)row.y + 46, 17, Fade(select_ink, 0.78f));

    if (info->completed) {
        const char *tag = "Concluído";
        int width = ui_measure_bold(ui, tag, 15);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 18), (int)row.y + 12,
                     15, select_orange);
    } else if (info->guardian_defeated) {
        const char *tag = "Guardião vencido";
        int width = ui_measure_bold(ui, tag, 15);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 18), (int)row.y + 12,
                     15, select_green);
    }

    if (!load_mode && focused) {
        const char *tag = "Substituir";
        int width = ui_measure_bold(ui, tag, 15);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 18), (int)row.y + 68,
                     15, select_orange);
    }
}

void save_select_screen_draw(const UiTheme *ui, const SaveSelectScreen *screen,
                             const SaveStore *store)
{
    if (!screen || !store) return;
    bool load_mode = screen->mode == SAVE_SELECT_MODE_LOAD;
    DrawRectangle(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT,
                  Fade((Color){10, 22, 16, 255}, 0.72f));
    ui_botanical_panel(ui, select_panel);

    const char *title = load_mode ? "Carregar jogo" : "Novo jogo";
    int width = ui_measure_bold(ui, title, 42);
    ui_text_bold(ui, title, (GAME_SCREEN_WIDTH - width) / 2, 104, 42, select_ink);
    const char *subtitle = load_mode ? "Escolha um dos três espaços"
                                     : "Escolha o espaço da nova campanha";
    width = ui_measure_bold(ui, subtitle, 18);
    ui_text_bold(ui, subtitle, (GAME_SCREEN_WIDTH - width) / 2, 152, 18, select_green);
    DrawRectangle(286, 176, 708, 2, Fade(select_ink, 0.35f));

    for (int i = 0; i < SAVE_SLOT_COUNT; i++) draw_slot(ui, screen, store, i);

    Rectangle back = save_select_back_bounds();
    DrawRectangleRounded(back, 0.25f, 6, select_row_focus);
    DrawRectangleRoundedLinesEx(back, 0.25f, 6, 3, select_orange);
    const char *back_label = "Voltar";
    width = ui_measure_bold(ui, back_label, 24);
    ui_text_bold(ui, back_label, (int)(back.x + (back.width - width) * 0.5f),
                 (int)back.y + 11, 24, select_ink);

    if (screen->message[0]) {
        width = ui_measure(ui, screen->message, 17);
        ui_text(ui, screen->message, (GAME_SCREEN_WIDTH - width) / 2, 522, 17, select_orange);
    }

    const char *hint;
    if (input_gamepad_active())
        hint = load_mode ? "D-pad: escolher  |  A: carregar  |  B: voltar"
                         : "D-pad: escolher  |  A: iniciar  |  B: voltar";
    else
        hint = load_mode ? "Setas/WASD: escolher  |  ENTER: carregar  |  ESC: voltar"
                         : "Setas/WASD: escolher  |  ENTER: iniciar  |  ESC: voltar";
    width = ui_measure_bold(ui, hint, 17);
    ui_text_bold(ui, hint, (GAME_SCREEN_WIDTH - width) / 2, 632, 17, select_cream);
}
