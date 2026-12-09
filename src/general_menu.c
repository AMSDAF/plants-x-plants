/* Desenha e navega o menu geral de pausa com time, itens e páginas provisórias. */
#include "general_menu.h"
#include "game_view.h"
#include "input_map.h"

#include <stdio.h>

static const Color menu_ink = {24, 52, 30, 255};
static const Color menu_cream = {253, 245, 216, 255};
static const Color menu_orange = {190, 93, 28, 255};
static const Color menu_green = {53, 76, 43, 255};
static const Color menu_row = {231, 222, 193, 255};
static const Color menu_row_focus = {255, 246, 214, 255};
static const Color menu_health = {74, 140, 66, 255};
static const Color menu_warning = {201, 150, 40, 255};
static const Color menu_danger = {178, 64, 52, 255};

static const Rectangle menu_panel = {340, 60, 600, 610};
static const Rectangle page_back_button = {788, 598, 120, 44};
static const Rectangle page_content = {382, 168, 516, 388};

#define ITEM_VISIBLE_ROWS 5
#define TEAM_VISIBLE_ROWS 4
#define ITEM_ROW_HEIGHT 62.0f
#define ITEM_ROW_STRIDE 70.0f
#define TEAM_ROW_HEIGHT 76.0f
#define TEAM_ROW_STRIDE 84.0f

static const char *const option_labels[GENERAL_MENU_OPTION_COUNT] = {
    "Time", "Itens", "Opções", "Salvar", "Sair para o menu", "Sair do jogo"
};

static const char *const page_titles[GENERAL_MENU_OPTION_COUNT] = {
    "Time", "Itens", "Opções", "Salvar"
};

static const char *const page_descriptions[GENERAL_MENU_OPTION_COUNT] = {
    "Estrutura reservada para a gestão do time.\n"
    "Aqui serão exibidos os integrantes, os atributos e a ordem da equipe.",
    "Estrutura reservada para a mochila.\n"
    "Aqui serão listados os itens, as quantidades e o uso de cada item.",
    "Estrutura reservada para as opções.\n"
    "Aqui ficarão áudio, controles, tela e outras preferências.",
    "Estrutura reservada para o salvamento.\n"
    "O progresso ainda não é gravado; esta tela será conectada ao sistema de save."
};

Rectangle general_menu_option_bounds(int index)
{
    return (Rectangle){380, 176 + index * 66, 520, 56};
}

Rectangle general_menu_option_icon_bounds(int index)
{
    Rectangle row = general_menu_option_bounds(index);
    return (Rectangle){row.x + 10, row.y + 8, 40, 40};
}

static Rectangle item_row_bounds(int visible_index)
{
    return (Rectangle){page_content.x, page_content.y + 4 + visible_index * ITEM_ROW_STRIDE,
                       page_content.width, ITEM_ROW_HEIGHT};
}

static Rectangle team_row_bounds(int visible_index)
{
    return (Rectangle){page_content.x, page_content.y + 4 + visible_index * TEAM_ROW_STRIDE,
                       page_content.width, TEAM_ROW_HEIGHT};
}

static Rectangle save_row_bounds(int index)
{
    return (Rectangle){page_content.x, page_content.y + 4 + index * 112,
                       page_content.width, 98};
}

static const char *save_location_label(WorldLocation location)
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

static void save_elapsed_label(double elapsed, char *output, size_t capacity)
{
    if (elapsed < 0) elapsed = 0;
    int total = (int)(elapsed + 0.5);
    snprintf(output, capacity, "%d:%02d", total / 60, total % 60);
}

static const char *status_label(PlantStatusType type)
{
    switch (type) {
        case PLANT_STATUS_POISON: return "Veneno";
        case PLANT_STATUS_BURN: return "Queimadura";
        case PLANT_STATUS_LUCK: return "Sorte";
        case PLANT_STATUS_PARALYZED: return "Paralisia";
        case PLANT_STATUS_HOST: return "Hospedeiro";
        case PLANT_STATUS_SPEED_BOOST: return "Velocidade+";
        case PLANT_STATUS_ATTACK_BOOST: return "Ataque+";
        case PLANT_STATUS_DEFENSE_BOOST: return "Defesa+";
        case PLANT_STATUS_ACCURACY_BOOST: return "Precisão+";
        case PLANT_STATUS_ATTACK_DOWN: return "Ataque-";
        case PLANT_STATUS_DEFENSE_DOWN: return "Defesa-";
        case PLANT_STATUS_SPEED_DOWN: return "Velocidade-";
        default: return "Efeito";
    }
}

static const char *move_category_label(MoveCategory category)
{
    switch (category) {
        case MOVE_CATEGORY_PHYSICAL: return "Físico";
        case MOVE_CATEGORY_RANGED: return "À distância";
        case MOVE_CATEGORY_STATUS: return "Atributo";
        default: return "Golpe";
    }
}

static const char *move_stat_label(MoveStat stat)
{
    switch (stat) {
        case MOVE_STAT_ATTACK: return "ataque";
        case MOVE_STAT_DEFENSE: return "defesa";
        case MOVE_STAT_SPEED: return "velocidade";
        default: return "atributo";
    }
}

static void status_summary(const Plant *plant, char *out, size_t capacity)
{
    if (capacity == 0) return;
    out[0] = '\0';
    if (!plant || plant->status_count <= 0) {
        snprintf(out, capacity, "Sem status ativo");
        return;
    }
    size_t used = 0;
    for (int i = 0; i < plant->status_count && i < PLANT_STATUS_COUNT; i++) {
        int written = snprintf(out + used, capacity - used, "%s%s",
                               used ? ", " : "", status_label(plant->statuses[i].type));
        if (written < 0 || (size_t)written >= capacity - used) break;
        used += (size_t)written;
    }
}

static void draw_health_bar(Rectangle bounds, const Plant *plant)
{
    float ratio = 0.0f;
    if (plant && plant->max_hp > 0)
        ratio = (float)plant->current_hp / (float)plant->max_hp;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    DrawRectangleRounded(bounds, 0.5f, 6, menu_row);
    if (ratio > 0.0f) {
        Color fill = ratio > 0.5f ? menu_health : ratio > 0.25f ? menu_warning : menu_danger;
        Rectangle filled = bounds;
        filled.width *= ratio;
        DrawRectangleRounded(filled, 0.5f, 6, fill);
    }
    DrawRectangleRoundedLinesEx(bounds, 0.5f, 6, 1, Fade(menu_ink, 0.45f));
}

static void draw_page_header(const UiTheme *ui, const char *title, const char *subtitle)
{
    int width = ui_measure_bold(ui, title, 42);
    ui_text_bold(ui, title, (GAME_SCREEN_WIDTH - width) / 2, 86, 42, menu_ink);
    if (subtitle && subtitle[0]) {
        width = ui_measure_bold(ui, subtitle, 18);
        ui_text_bold(ui, subtitle, (GAME_SCREEN_WIDTH - width) / 2, 130, 18, menu_green);
    }
    DrawRectangle(378, 150, 524, 2, Fade(menu_ink, 0.35f));
}

static void draw_back_button(const UiTheme *ui)
{
    DrawRectangleRounded(page_back_button, 0.25f, 6, menu_row_focus);
    DrawRectangleRoundedLinesEx(page_back_button, 0.25f, 6, 3, menu_orange);
    const char *label = "Voltar";
    int width = ui_measure_bold(ui, label, 24);
    ui_text_bold(ui, label, (int)(page_back_button.x + (page_back_button.width - width) * 0.5f),
                 (int)page_back_button.y + 9, 24, menu_ink);
}

static void draw_page_status(const UiTheme *ui, const GeneralMenu *menu, const char *hint)
{
    if (menu->message[0]) {
        ui_text_wrap(ui, menu->message, (Rectangle){page_content.x, 528, page_content.width, 52},
                     16, menu_green, false);
    } else if (hint && hint[0]) {
        ui_text(ui, hint, page_content.x, 532, 16, Fade(menu_ink, 0.62f));
    }
}

/* Pictogramas provisórios: trocar por DrawTexturePro mantendo os mesmos limites. */
static void draw_option_icon(int index, bool focused)
{
    Rectangle icon = general_menu_option_icon_bounds(index);
    Color background = focused ? menu_orange : menu_green;
    Color foreground = menu_cream;
    Vector2 center = {icon.x + icon.width * 0.5f, icon.y + icon.height * 0.5f};
    DrawRectangleRounded(icon, 0.24f, 6, background);

    switch ((GeneralMenuOption)index) {
        case GENERAL_MENU_TEAM:
            DrawRectangleRounded((Rectangle){icon.x + 9, icon.y + 17, 6, 15}, 0.4f, 4, foreground);
            DrawRectangleRounded((Rectangle){icon.x + 17, icon.y + 11, 6, 21}, 0.4f, 4, foreground);
            DrawRectangleRounded((Rectangle){icon.x + 25, icon.y + 20, 6, 12}, 0.4f, 4, foreground);
            break;
        case GENERAL_MENU_ITEMS:
            DrawRectangleRounded((Rectangle){icon.x + 8, icon.y + 16, 24, 16}, 0.25f, 4, foreground);
            DrawRectangleRoundedLinesEx((Rectangle){icon.x + 14, icon.y + 9, 12, 9}, 0.5f, 4, 2, foreground);
            break;
        case GENERAL_MENU_OPTIONS:
            DrawCircleV(center, 9, foreground);
            DrawRectangleRec((Rectangle){center.x - 2, icon.y + 5, 4, 5}, foreground);
            DrawRectangleRec((Rectangle){center.x - 2, icon.y + 30, 4, 5}, foreground);
            DrawRectangleRec((Rectangle){icon.x + 5, center.y - 2, 5, 4}, foreground);
            DrawRectangleRec((Rectangle){icon.x + 30, center.y - 2, 5, 4}, foreground);
            break;
        case GENERAL_MENU_SAVE:
            DrawRectangleRounded((Rectangle){icon.x + 8, icon.y + 7, 24, 26}, 0.15f, 3, foreground);
            DrawRectangleRec((Rectangle){icon.x + 13, icon.y + 10, 14, 7}, background);
            DrawRectangleRec((Rectangle){icon.x + 14, icon.y + 22, 12, 8}, background);
            break;
        case GENERAL_MENU_EXIT_TO_MENU:
            DrawRectangleRoundedLinesEx((Rectangle){icon.x + 7, icon.y + 8, 14, 24}, 0.1f, 3, 2, foreground);
            DrawLineEx((Vector2){icon.x + 19, center.y}, (Vector2){icon.x + 29, center.y}, 3, foreground);
            DrawTriangle((Vector2){icon.x + 29, center.y - 6}, (Vector2){icon.x + 29, center.y + 6},
                         (Vector2){icon.x + 36, center.y}, foreground);
            break;
        case GENERAL_MENU_EXIT_GAME:
            DrawCircleLinesV(center, 10, foreground);
            DrawLineEx((Vector2){center.x, center.y - 13}, (Vector2){center.x, center.y - 1}, 3, foreground);
            break;
        default:
            break;
    }
}

static void draw_option_row(const UiTheme *ui, const GeneralMenu *menu, int index)
{
    Rectangle row = general_menu_option_bounds(index);
    bool focused = menu->cursor == index;
    DrawRectangleRounded(row, 0.22f, 6, focused ? menu_row_focus : menu_row);
    if (focused) {
        DrawRectangleRoundedLinesEx(row, 0.22f, 6, 3, menu_orange);
        DrawRectangleRec((Rectangle){row.x, row.y + 12, 5, row.height - 24}, menu_orange);
        DrawTriangle((Vector2){row.x + row.width - 34, row.y + row.height * 0.5f - 7},
                     (Vector2){row.x + row.width - 34, row.y + row.height * 0.5f + 7},
                     (Vector2){row.x + row.width - 26, row.y + row.height * 0.5f}, menu_orange);
    }
    draw_option_icon(index, focused);
    ui_text_bold(ui, option_labels[index], (int)row.x + 64, (int)row.y + 15, 26, menu_ink);
}

static void draw_footer(const UiTheme *ui, const char *first, const char *second)
{
    int width = ui_measure_bold(ui, first, 18);
    ui_text_bold(ui, first, (GAME_SCREEN_WIDTH - width) / 2, 594, 18, menu_ink);
    width = ui_measure_bold(ui, second, 18);
    ui_text_bold(ui, second, (GAME_SCREEN_WIDTH - width) / 2, 620, 18, menu_ink);
}

static void draw_main_page(const UiTheme *ui, const GeneralMenu *menu)
{
    const char *title = "Menu geral";
    int width = ui_measure_bold(ui, title, 42);
    ui_text_bold(ui, title, (GAME_SCREEN_WIDTH - width) / 2, 86, 42, menu_ink);
    const char *subtitle = "A aventura está pausada";
    width = ui_measure_bold(ui, subtitle, 20);
    ui_text_bold(ui, subtitle, (GAME_SCREEN_WIDTH - width) / 2, 136, 20, menu_green);
    DrawRectangle(378, 164, 524, 2, Fade(menu_ink, 0.35f));

    for (int i = 0; i < GENERAL_MENU_OPTION_COUNT; i++) draw_option_row(ui, menu, i);

    if (menu->message[0]) {
        int message_width = ui_measure(ui, menu->message, 16);
        ui_text(ui, menu->message, (GAME_SCREEN_WIDTH - message_width) / 2, 566, 16, menu_green);
    }

    if (input_gamepad_active())
        draw_footer(ui, "D-pad: navegar  |  A: abrir", "B: fechar");
    else
        draw_footer(ui, "Setas/WASD: navegar  |  ENTER/Espaço: abrir", "ESC: fechar");
}

static void draw_stub_page(const UiTheme *ui, const GeneralMenu *menu)
{
    int index = (int)menu->page - (int)GENERAL_MENU_PAGE_TEAM;
    if (index < 0 || index >= 4) index = 0;
    draw_page_header(ui, page_titles[index], NULL);

    DrawRectangleRounded(page_content, 0.06f, 4, menu_row);
    DrawRectangleRoundedLinesEx(page_content, 0.06f, 4, 2, Fade(menu_green, 0.55f));
    ui_text_wrap(ui, page_descriptions[index],
                 (Rectangle){page_content.x + 26, page_content.y + 26,
                             page_content.width - 52, page_content.height - 52},
                 22, menu_ink, false);

    draw_back_button(ui);
    ui_text_bold(ui, input_gamepad_active() ? "B: voltar ao menu" : "ESC: voltar ao menu",
                 382, 612, 18, menu_ink);
}

static void draw_item_row(const UiTheme *ui, const GeneralMenu *menu, const Team *team,
                          const Inventory *inventory, int slot_index, int visible_index)
{
    const InventorySlot *slot = &inventory->slots[slot_index];
    const ItemDefinition *definition = Item_GetDefinition(slot->item_id);
    Rectangle row = item_row_bounds(visible_index);
    bool focused = menu->page_cursor == slot_index;
    bool usable_now = definition && definition->usable &&
        (!Item_NeedsPlantTarget(definition) || Item_TeamHasTarget(definition, team));
    Color title_color = usable_now ? menu_ink : Fade(menu_ink, 0.45f);

    DrawRectangleRounded(row, 0.14f, 5, focused ? menu_row_focus : menu_row);
    if (focused) {
        DrawRectangleRoundedLinesEx(row, 0.14f, 5, 3, menu_orange);
        DrawRectangleRec((Rectangle){row.x, row.y + 12, 5, row.height - 24}, menu_orange);
    }

    Rectangle icon = {row.x + 12, row.y + 14, 34, 34};
    DrawRectangleRounded(icon, 0.3f, 6, usable_now ? menu_green : Fade(menu_green, 0.45f));
    DrawCircleV((Vector2){icon.x + icon.width * 0.5f, icon.y + icon.height * 0.5f}, 7, menu_cream);

    const char *name = definition ? definition->name : "Item desconhecido";
    const char *description = definition ? definition->description : "Sem descrição.";
    ui_text_bold(ui, name, (int)row.x + 58, (int)row.y + 7, 21, title_color);
    ui_text(ui, description, (int)row.x + 58, (int)row.y + 34, 15, Fade(menu_ink, 0.72f));

    char amount[24];
    snprintf(amount, sizeof amount, "x%d", slot->quantity);
    int amount_width = ui_measure(ui, amount, 20);
    ui_text(ui, amount, (int)(row.x + row.width - 16 - amount_width), (int)row.y + 8, 20, menu_ink);
}

static void draw_items_page(const UiTheme *ui, const GeneralMenu *menu, const Team *team,
                            const Inventory *inventory)
{
    draw_page_header(ui, "Itens", "Mochila da expedição");
    int count = inventory ? inventory->count : 0;
    if (count < 0) count = 0;
    if (count > INVENTORY_CAPACITY) count = INVENTORY_CAPACITY;

    if (count == 0) {
        const char *empty = "A mochila está vazia.";
        int width = ui_measure_bold(ui, empty, 24);
        ui_text_bold(ui, empty, (GAME_SCREEN_WIDTH - width) / 2, 300, 24, menu_green);
    } else {
        int first = menu->scroll;
        if (first < 0) first = 0;
        if (first > count - 1) first = count - 1;
        for (int i = first; i < count && i < first + ITEM_VISIBLE_ROWS; i++)
            draw_item_row(ui, menu, team, inventory, i, i - first);

        if (count > ITEM_VISIBLE_ROWS) {
            char position[32];
            snprintf(position, sizeof position, "%d-%d de %d", first + 1,
                     first + ITEM_VISIBLE_ROWS < count ? first + ITEM_VISIBLE_ROWS : count, count);
            int width = ui_measure(ui, position, 15);
            ui_text(ui, position, (int)(page_content.x + page_content.width - width),
                    (int)(page_content.y + page_content.height - 22), 15, Fade(menu_ink, 0.6f));
        }
    }

    const char *hint = count > 0 ? "ENTER: usar item ou escolher a planta" : "Nenhum item disponível";
    draw_page_status(ui, menu, hint);
    draw_back_button(ui);
    ui_text_bold(ui, input_gamepad_active() ? "B: voltar ao menu" : "ESC: voltar ao menu",
                 382, 612, 18, menu_ink);
}

static void draw_save_row(const UiTheme *ui, const GeneralMenu *menu,
                          const SaveStore *saves, int index, bool load_mode)
{
    Rectangle row = save_row_bounds(index);
    bool focused = menu->page_cursor == index;
    bool occupied = saves && saves->slots[index].occupied;
    const SaveSlotInfo *info = occupied ? &saves->slots[index] : NULL;

    DrawRectangleRounded(row, 0.14f, 5, focused ? menu_row_focus : menu_row);
    if (focused) {
        DrawRectangleRoundedLinesEx(row, 0.14f, 5, 3,
                                    load_mode && !occupied ? Fade(menu_green, 0.6f) : menu_orange);
        DrawRectangleRec((Rectangle){row.x, row.y + 14, 5, row.height - 28}, menu_orange);
    }

    char title[32];
    snprintf(title, sizeof title, "Espaço %d", index + 1);
    ui_text_bold(ui, title, (int)row.x + 18, (int)row.y + 11, 22, menu_ink);
    if (!info) {
        ui_text(ui, load_mode ? "Vazio — nenhum progresso para carregar."
                              : "Vazio — pronto para receber este progresso.",
                (int)row.x + 160, (int)row.y + 13, 17, Fade(menu_ink, 0.6f));
        return;
    }

    const char *name = info->player_name[0] ? info->player_name : "Treinador sem nome";
    ui_text_bold(ui, name, (int)row.x + 160, (int)row.y + 11, 22, menu_ink);

    char elapsed[24];
    save_elapsed_label(info->elapsed, elapsed, sizeof elapsed);
    char details[160];
    snprintf(details, sizeof details, "%s  •  %d planta%s  •  %d item%s  •  %s",
             save_location_label(info->location), info->team_count,
             info->team_count == 1 ? "" : "s", info->item_count,
             info->item_count == 1 ? "" : "s", elapsed);
    ui_text(ui, details, (int)row.x + 18, (int)row.y + 52, 16, Fade(menu_ink, 0.76f));

    if (info->completed) {
        const char *tag = "Concluído";
        int width = ui_measure_bold(ui, tag, 15);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 18), (int)row.y + 12,
                     15, menu_orange);
    } else if (info->guardian_defeated) {
        const char *tag = "Guardião vencido";
        int width = ui_measure_bold(ui, tag, 15);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 18), (int)row.y + 12,
                     15, menu_green);
    }
}

static void draw_save_page(const UiTheme *ui, const GeneralMenu *menu,
                           const SaveStore *saves, bool load_mode, bool enabled)
{
    draw_page_header(ui, load_mode ? "Carregar" : "Salvar",
                     load_mode ? "Escolha o progresso para retomar"
                               : "Escolha onde gravar o progresso");
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) draw_save_row(ui, menu, saves, i, load_mode);

    const char *hint;
    if (!enabled)
        hint = load_mode ? "Não é possível carregar durante combates ou interações."
                         : "Não é possível salvar durante combates ou interações.";
    else
        hint = load_mode ? "ENTER: carregar o espaço escolhido  |  ESC: voltar"
                         : "ENTER: gravar no espaço escolhido  |  ESC: voltar";
    draw_page_status(ui, menu, hint);
    draw_back_button(ui);
    ui_text_bold(ui, input_gamepad_active() ? "B: voltar ao menu" : "ESC: voltar ao menu",
                 382, 612, 18, menu_ink);
}

static void draw_team_row(const UiTheme *ui, const GeneralMenu *menu, const Team *team,
                          int plant_index, int visible_index)
{
    const Plant *plant = &team->plants[plant_index];
    Rectangle row = team_row_bounds(visible_index);
    bool focused = menu->page_cursor == plant_index;
    bool active = plant_index == team->active_index;
    bool target_mode = menu->pending_item >= 0;
    const ItemDefinition *item = target_mode ? Item_GetDefinition((ItemId)menu->pending_item) : NULL;
    bool valid_target = !target_mode || (item && Item_CanUseOnPlant(item, plant));

    DrawRectangleRounded(row, 0.13f, 5,
                         focused ? menu_row_focus : valid_target ? menu_row : Fade(menu_row, 0.65f));
    if (focused) {
        DrawRectangleRoundedLinesEx(row, 0.13f, 5, 3,
                                    target_mode && valid_target ? menu_health : menu_orange);
        DrawRectangleRec((Rectangle){row.x, row.y + 12, 5, row.height - 24},
                         target_mode && valid_target ? menu_health : menu_orange);
    }

    Color name_color = Plant_IsAlive(plant) ? menu_ink : Fade(menu_ink, 0.5f);
    ui_text_bold(ui, TextFormat("%s · Nv %d", plant->name_pt, plant->level),
                 (int)row.x + 16, (int)row.y + 8, 22, name_color);

    if (active) {
        const char *tag = "ATIVO";
        int width = ui_measure_bold(ui, tag, 14);
        DrawRectangleRounded((Rectangle){row.x + row.width - width - 28, row.y + 9, width + 16, 22},
                             0.35f, 5, menu_orange);
        ui_text_bold(ui, tag, (int)(row.x + row.width - width - 20), (int)row.y + 12, 14, menu_cream);
    }

    char health[32];
    snprintf(health, sizeof health, "%d/%d", plant->current_hp, plant->max_hp);
    int health_width = ui_measure_bold(ui, health, 18);
    ui_text_bold(ui, health, (int)(row.x + row.width - 16 - health_width), (int)row.y + 40,
                 18, Plant_IsAlive(plant) ? menu_ink : menu_danger);

    draw_health_bar((Rectangle){row.x + 16, row.y + 30, row.width - 190, 9}, plant);

    char status[160];
    status_summary(plant, status, sizeof status);
    ui_text(ui, status, (int)row.x + 16, (int)row.y + 50, 15, Fade(menu_ink, 0.7f));

    if (target_mode) {
        const char *badge = valid_target ? "Aplicar" : "Indisponível";
        int width = ui_measure_bold(ui, badge, 15);
        ui_text_bold(ui, badge, (int)(row.x + row.width - 16 - width), (int)row.y + 52,
                     15, valid_target ? menu_health : Fade(menu_ink, 0.45f));
    } else if (focused) {
        DrawTriangle((Vector2){row.x + row.width - 34, row.y + row.height * 0.5f - 7},
                     (Vector2){row.x + row.width - 34, row.y + row.height * 0.5f + 7},
                     (Vector2){row.x + row.width - 26, row.y + row.height * 0.5f}, menu_orange);
    }
}

static void draw_team_detail(const UiTheme *ui, const GeneralMenu *menu, const Team *team)
{
    int index = menu->detail_index;
    if (index < 0 || index >= team->count) return;
    const Plant *plant = &team->plants[index];

    char subtitle[64];
    snprintf(subtitle, sizeof subtitle, "Detalhes de %s", plant->name_pt);
    draw_page_header(ui, "Time", subtitle);

    DrawRectangleRounded(page_content, 0.05f, 4, menu_row);
    DrawRectangleRoundedLinesEx(page_content, 0.05f, 4, 2, Fade(menu_green, 0.55f));

    int left_x = (int)page_content.x + 20;
    int right_x = (int)page_content.x + 270;
    int y = (int)page_content.y + 16;

    ui_text_bold(ui, TextFormat("%s · Nv %d", plant->name_pt, plant->level),
                 left_x, y, 26, menu_ink);
    y += 36;

    char line[96];
    snprintf(line, sizeof line, "Vida: %d/%d", plant->current_hp, plant->max_hp);
    ui_text(ui, line, left_x, y, 18, menu_ink);
    y += 24;
    draw_health_bar((Rectangle){(float)left_x, (float)y, 220, 10}, plant);
    y += 26;

    snprintf(line, sizeof line, "Ataque: %d", plant->attack);
    ui_text(ui, line, left_x, y, 17, menu_ink);
    y += 22;
    snprintf(line, sizeof line, "Defesa: %d", plant->defense);
    ui_text(ui, line, left_x, y, 17, menu_ink);
    y += 22;
    snprintf(line, sizeof line, "Velocidade: %d", plant->speed);
    ui_text(ui, line, left_x, y, 17, menu_ink);
    y += 22;
    int needed = Plant_GetExperienceToNextLevel(plant->level);
    if (needed > 0)
        snprintf(line, sizeof line, "XP: %d/%d", plant->experience, needed);
    else
        snprintf(line, sizeof line, "XP: nível máximo");
    ui_text(ui, line, left_x, y, 17, menu_ink);
    y += 28;

    ui_text_bold(ui, "Status", left_x, y, 19, menu_ink);
    y += 24;
    if (plant->status_count == 0) {
        ui_text(ui, "Nenhum status ativo.", left_x, y, 16, Fade(menu_ink, 0.7f));
    } else {
        int shown = 0;
        for (int i = 0; i < plant->status_count && i < PLANT_STATUS_COUNT; i++) {
            if (y > (int)(page_content.y + page_content.height) - 24) break;
            const PlantStatus *status = &plant->statuses[i];
            if (status->remaining_turns > 0)
                snprintf(line, sizeof line, "%s (%d turnos)", status_label(status->type),
                         status->remaining_turns);
            else
                snprintf(line, sizeof line, "%s", status_label(status->type));
            ui_text(ui, line, left_x, y, 16, menu_ink);
            y += 20;
            shown++;
        }
        if (shown < plant->status_count)
            ui_text(ui, "...", left_x, y, 16, Fade(menu_ink, 0.7f));
    }

    int right_y = (int)page_content.y + 16;
    ui_text_bold(ui, "Golpes", right_x, right_y, 19, menu_ink);
    right_y += 28;
    for (int i = 0; i < MAX_MOVES; i++) {
        const Move *move = &plant->moves[i];
        if (move->name[0] == '\0') continue;
        ui_text_bold(ui, move->name, right_x, right_y, 18, menu_ink);
        right_y += 22;
        if (move->effect == MOVE_EFFECT_DAMAGE) {
            snprintf(line, sizeof line, "%s  Poder %d  Precisão %d%%",
                     move_category_label(move->category), move->power, move->accuracy);
        } else {
            snprintf(line, sizeof line, "%s  %s %s", move_category_label(move->category),
                     move->effect == MOVE_EFFECT_ATTRIBUTE ? "altera" : "",
                     move_stat_label(move->stat));
        }
        ui_text(ui, line, right_x, right_y, 15, Fade(menu_ink, 0.75f));
        right_y += 26;
    }

    draw_back_button(ui);
    ui_text_bold(ui, input_gamepad_active() ? "B: voltar à lista" : "ESC: voltar à lista",
                 382, 612, 18, menu_ink);
}

static void draw_team_page(const UiTheme *ui, const GeneralMenu *menu, const Team *team)
{
    if (!team) return;
    if (menu->detail_index >= 0) {
        draw_team_detail(ui, menu, team);
        return;
    }

    const ItemDefinition *item = menu->pending_item >= 0
        ? Item_GetDefinition((ItemId)menu->pending_item) : NULL;
    char subtitle[128];
    if (item)
        snprintf(subtitle, sizeof subtitle, "Escolha quem recebe %s", item->name);
    else
        snprintf(subtitle, sizeof subtitle, "Reordene com E; fora de batalha a 1ª entra em campo");
    draw_page_header(ui, "Time", subtitle);

    int count = team->count;
    if (count < 0) count = 0;
    if (count > MAX_TEAM_SIZE) count = MAX_TEAM_SIZE;
    if (count == 0) {
        const char *empty = "Nenhuma planta equipada.";
        int width = ui_measure_bold(ui, empty, 24);
        ui_text_bold(ui, empty, (GAME_SCREEN_WIDTH - width) / 2, 300, 24, menu_green);
    } else {
        for (int i = 0; i < count && i < TEAM_VISIBLE_ROWS; i++)
            draw_team_row(ui, menu, team, i, i);
    }

    const char *hint = item
        ? "ENTER: aplicar o item  |  ESC: cancelar"
        : "ENTER: ver detalhes  |  E: subir planta  |  ESC: voltar";
    draw_page_status(ui, menu, hint);
    draw_back_button(ui);
    ui_text_bold(ui, input_gamepad_active() ? "B: voltar ao menu" : "ESC: voltar ao menu",
                 382, 612, 18, menu_ink);
}

void general_menu_init(GeneralMenu *menu)
{
    *menu = (GeneralMenu){0};
    menu->page = GENERAL_MENU_PAGE_MAIN;
    menu->detail_index = -1;
    menu->pending_item = -1;
    menu->reorder_from = -1;
    menu->reorder_to = -1;
    menu->requested_slot = -1;
}

void general_menu_open(GeneralMenu *menu)
{
    if (menu->open) return;
    menu->open = true;
    menu->cursor = 0;
    menu->page = GENERAL_MENU_PAGE_MAIN;
    menu->page_cursor = 0;
    menu->scroll = 0;
    menu->detail_index = -1;
    menu->pending_item = -1;
    menu->reorder_from = -1;
    menu->reorder_to = -1;
    menu->requested_slot = -1;
    menu->message[0] = '\0';
    menu->pointer = (UiPointer){0};
}

static void enter_page(GeneralMenu *menu, GeneralMenuPage page)
{
    menu->page = page;
    menu->page_cursor = 0;
    menu->scroll = 0;
    menu->detail_index = -1;
    menu->pending_item = -1;
    menu->reorder_from = -1;
    menu->reorder_to = -1;
    menu->requested_slot = -1;
    menu->message[0] = '\0';
}

void general_menu_open_page(GeneralMenu *menu, GeneralMenuPage page)
{
    general_menu_open(menu);
    if (menu->open && page != GENERAL_MENU_PAGE_MAIN) enter_page(menu, page);
}

static void keep_cursor_visible(GeneralMenu *menu, int count, int visible)
{
    if (menu->page_cursor < 0) menu->page_cursor = 0;
    if (count <= 0) { menu->page_cursor = 0; menu->scroll = 0; return; }
    if (menu->page_cursor >= count) menu->page_cursor = count - 1;
    if (menu->scroll > count - 1) menu->scroll = count - 1;
    if (menu->scroll < 0) menu->scroll = 0;
    if (menu->page_cursor < menu->scroll) menu->scroll = menu->page_cursor;
    if (menu->page_cursor >= menu->scroll + visible) menu->scroll = menu->page_cursor - visible + 1;
}

static int first_valid_target(const ItemDefinition *item, const Team *team)
{
    if (!item || !team || team->count <= 0) return 0;
    for (int i = 0; i < team->count && i < MAX_TEAM_SIZE; i++)
        if (Item_CanUseOnPlant(item, &team->plants[i])) return i;
    return 0;
}

static void move_cursor(GeneralMenu *menu, int count, bool up, bool down)
{
    if (count <= 0) return;
    if (up && !down) menu->page_cursor = (menu->page_cursor + count - 1) % count;
    if (down && !up) menu->page_cursor = (menu->page_cursor + 1) % count;
}

static GeneralMenuAction update_main(GeneralMenu *menu, bool can_save, bool can_load)
{
    if (input_back_pressed() || IsKeyPressed(KEY_F1)) {
        menu->open = false;
        return GENERAL_MENU_ACTION_CLOSE;
    }
    if (IsKeyPressed(KEY_F4)) {
        enter_page(menu, GENERAL_MENU_PAGE_ITEMS);
        return GENERAL_MENU_ACTION_NONE;
    }
    if (IsKeyPressed(KEY_F5)) {
        enter_page(menu, GENERAL_MENU_PAGE_TEAM);
        return GENERAL_MENU_ACTION_NONE;
    }
    if (IsKeyPressed(KEY_F2)) {
        enter_page(menu, GENERAL_MENU_PAGE_SAVE);
        if (!can_save)
            snprintf(menu->message, sizeof menu->message,
                     "Não é possível salvar durante combates ou interações.");
        return GENERAL_MENU_ACTION_NONE;
    }
    if (IsKeyPressed(KEY_F3) && can_load) {
        enter_page(menu, GENERAL_MENU_PAGE_LOAD);
        return GENERAL_MENU_ACTION_NONE;
    }

    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    if (up && !down)
        menu->cursor = (menu->cursor + GENERAL_MENU_OPTION_COUNT - 1) % GENERAL_MENU_OPTION_COUNT;
    if (down && !up)
        menu->cursor = (menu->cursor + 1) % GENERAL_MENU_OPTION_COUNT;

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    bool clicked_option = false;
    for (int i = 0; i < GENERAL_MENU_OPTION_COUNT; i++) {
        Rectangle bounds = general_menu_option_bounds(i);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) menu->cursor = i;
        if (ui_pointer_clicked(&menu->pointer, bounds)) {
            menu->cursor = i;
            clicked_option = true;
        }
    }
    if (!input_confirm_pressed() && !clicked_option) return GENERAL_MENU_ACTION_NONE;

    switch ((GeneralMenuOption)menu->cursor) {
        case GENERAL_MENU_TEAM:
            enter_page(menu, GENERAL_MENU_PAGE_TEAM);
            break;
        case GENERAL_MENU_ITEMS:
            enter_page(menu, GENERAL_MENU_PAGE_ITEMS);
            break;
        case GENERAL_MENU_OPTIONS:
            enter_page(menu, GENERAL_MENU_PAGE_OPTIONS);
            break;
        case GENERAL_MENU_SAVE:
            enter_page(menu, GENERAL_MENU_PAGE_SAVE);
            if (!can_save)
                snprintf(menu->message, sizeof menu->message,
                         "Não é possível salvar durante combates ou interações.");
            break;
        case GENERAL_MENU_EXIT_TO_MENU:
            menu->open = false;
            return GENERAL_MENU_ACTION_EXIT_TO_MENU;
        case GENERAL_MENU_EXIT_GAME:
            menu->open = false;
            return GENERAL_MENU_ACTION_EXIT_GAME;
        default:
            break;
    }
    return GENERAL_MENU_ACTION_NONE;
}

static GeneralMenuAction update_team(GeneralMenu *menu, Team *team, Inventory *inventory)
{
    int count = team ? team->count : 0;
    if (count < 0) count = 0;
    if (count > MAX_TEAM_SIZE) count = MAX_TEAM_SIZE;

    if (menu->detail_index >= 0) {
        if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
            ui_pointer_clicked(&menu->pointer, page_back_button))
            menu->detail_index = -1;
        return GENERAL_MENU_ACTION_NONE;
    }

    if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
        ui_pointer_clicked(&menu->pointer, page_back_button)) {
        if (menu->pending_item >= 0) {
            menu->pending_item = -1;
            menu->page = GENERAL_MENU_PAGE_ITEMS;
            menu->page_cursor = 0;
            menu->scroll = 0;
            snprintf(menu->message, sizeof menu->message, "Uso de item cancelado.");
        } else {
            menu->page = GENERAL_MENU_PAGE_MAIN;
            menu->message[0] = '\0';
        }
        return GENERAL_MENU_ACTION_NONE;
    }
    if (count == 0) return GENERAL_MENU_ACTION_NONE;

    if (menu->page_cursor < 0) menu->page_cursor = 0;
    if (menu->page_cursor >= count) menu->page_cursor = count - 1;

    /* E sobe a planta selecionada; a que estava acima desce uma posição. */
    if (menu->pending_item < 0 && IsKeyPressed(KEY_E)) {
        if (menu->page_cursor > 0) {
            menu->reorder_from = menu->page_cursor;
            menu->reorder_to = menu->page_cursor - 1;
            menu->page_cursor--;
            menu->message[0] = '\0';
        }
        return GENERAL_MENU_ACTION_NONE;
    }

    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    int previous = menu->page_cursor;
    move_cursor(menu, count, up, down);
    keep_cursor_visible(menu, count, TEAM_VISIBLE_ROWS);
    if (previous != menu->page_cursor) menu->message[0] = '\0';

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    bool clicked_row = false;
    for (int i = 0; i < count && i < TEAM_VISIBLE_ROWS; i++) {
        Rectangle bounds = team_row_bounds(i);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) menu->page_cursor = i;
        if (ui_pointer_clicked(&menu->pointer, bounds)) {
            menu->page_cursor = i;
            clicked_row = true;
        }
    }
    if (!input_confirm_pressed() && !clicked_row) return GENERAL_MENU_ACTION_NONE;

    Plant *plant = &team->plants[menu->page_cursor];
    if (menu->pending_item >= 0) {
        const ItemDefinition *item = Item_GetDefinition((ItemId)menu->pending_item);
        if (item && Item_CanUseOnPlant(item, plant)) {
            Item_UseOnPlant(item, plant);
            Inventory_Remove(inventory, item->id, 1);
            snprintf(menu->message, sizeof menu->message, "%s usado em %s.",
                     item->name, plant->name_pt);
            menu->pending_item = -1;
            menu->page = GENERAL_MENU_PAGE_ITEMS;
            menu->page_cursor = 0;
            menu->scroll = 0;
        } else {
            snprintf(menu->message, sizeof menu->message, "%s não pode ser usado em %s.",
                     item ? item->name : "Este item", plant->name_pt);
        }
        return GENERAL_MENU_ACTION_NONE;
    }

    menu->detail_index = menu->page_cursor;
    menu->message[0] = '\0';
    return GENERAL_MENU_ACTION_NONE;
}

static GeneralMenuAction update_items(GeneralMenu *menu, Team *team, Inventory *inventory)
{
    if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
        ui_pointer_clicked(&menu->pointer, page_back_button)) {
        menu->page = GENERAL_MENU_PAGE_MAIN;
        menu->message[0] = '\0';
        return GENERAL_MENU_ACTION_NONE;
    }

    int count = inventory ? inventory->count : 0;
    if (count < 0) count = 0;
    if (count > INVENTORY_CAPACITY) count = INVENTORY_CAPACITY;
    if (count == 0) {
        menu->page_cursor = 0;
        menu->scroll = 0;
        return GENERAL_MENU_ACTION_NONE;
    }

    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    int previous = menu->page_cursor;
    move_cursor(menu, count, up, down);
    keep_cursor_visible(menu, count, ITEM_VISIBLE_ROWS);
    if (previous != menu->page_cursor) menu->message[0] = '\0';

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    bool clicked_row = false;
    for (int i = menu->scroll; i < count && i < menu->scroll + ITEM_VISIBLE_ROWS; i++) {
        Rectangle bounds = item_row_bounds(i - menu->scroll);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) menu->page_cursor = i;
        if (ui_pointer_clicked(&menu->pointer, bounds)) {
            menu->page_cursor = i;
            clicked_row = true;
        }
    }
    if (!input_confirm_pressed() && !clicked_row) return GENERAL_MENU_ACTION_NONE;

    const InventorySlot *slot = &inventory->slots[menu->page_cursor];
    const ItemDefinition *item = Item_GetDefinition(slot->item_id);
    if (!item) {
        snprintf(menu->message, sizeof menu->message, "Item desconhecido.");
    } else if (!item->usable) {
        snprintf(menu->message, sizeof menu->message, "%s ainda não pode ser usado.", item->name);
    } else if (Item_NeedsPlantTarget(item)) {
        if (!Item_TeamHasTarget(item, team)) {
            snprintf(menu->message, sizeof menu->message,
                     "Nenhuma planta pode receber %s agora.", item->name);
        } else {
            menu->pending_item = (int)item->id;
            menu->page = GENERAL_MENU_PAGE_TEAM;
            menu->detail_index = -1;
            menu->page_cursor = first_valid_target(item, team);
            snprintf(menu->message, sizeof menu->message,
                     "Escolha a planta que receberá %s.", item->name);
        }
    } else {
        snprintf(menu->message, sizeof menu->message, "%s não tem efeito utilizável agora.",
                 item->name);
    }
    return GENERAL_MENU_ACTION_NONE;
}

static GeneralMenuAction update_save_page(GeneralMenu *menu, bool can_save)
{
    if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
        ui_pointer_clicked(&menu->pointer, page_back_button)) {
        menu->page = GENERAL_MENU_PAGE_MAIN;
        menu->message[0] = '\0';
        return GENERAL_MENU_ACTION_NONE;
    }

    if (menu->page_cursor < 0) menu->page_cursor = 0;
    if (menu->page_cursor >= SAVE_SLOT_COUNT) menu->page_cursor = SAVE_SLOT_COUNT - 1;
    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    move_cursor(menu, SAVE_SLOT_COUNT, up, down);

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    bool clicked_row = false;
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
        Rectangle bounds = save_row_bounds(i);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) menu->page_cursor = i;
        if (ui_pointer_clicked(&menu->pointer, bounds)) {
            menu->page_cursor = i;
            clicked_row = true;
        }
    }
    if (!input_confirm_pressed() && !clicked_row) return GENERAL_MENU_ACTION_NONE;

    if (!can_save) {
        snprintf(menu->message, sizeof menu->message,
                 "Não é possível salvar durante combates ou interações.");
        return GENERAL_MENU_ACTION_NONE;
    }
    menu->requested_slot = menu->page_cursor;
    return GENERAL_MENU_ACTION_SAVE;
}

static GeneralMenuAction update_load_page(GeneralMenu *menu, const SaveStore *saves,
                                          bool can_load)
{
    if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
        ui_pointer_clicked(&menu->pointer, page_back_button)) {
        menu->page = GENERAL_MENU_PAGE_MAIN;
        menu->message[0] = '\0';
        return GENERAL_MENU_ACTION_NONE;
    }
    if (!saves) return GENERAL_MENU_ACTION_NONE;

    if (menu->page_cursor < 0) menu->page_cursor = 0;
    if (menu->page_cursor >= SAVE_SLOT_COUNT) menu->page_cursor = SAVE_SLOT_COUNT - 1;
    bool up = input_direction_pressed(INPUT_DIR_UP) || ui_nav_up();
    bool down = input_direction_pressed(INPUT_DIR_DOWN) || ui_nav_down();
    move_cursor(menu, SAVE_SLOT_COUNT, up, down);

    Vector2 mouse = GetMousePosition();
    Vector2 motion = GetMouseDelta();
    bool clicked_row = false;
    for (int i = 0; i < SAVE_SLOT_COUNT; i++) {
        Rectangle bounds = save_row_bounds(i);
        if (!CheckCollisionPointRec(mouse, bounds)) continue;
        if (motion.x != 0 || motion.y != 0) menu->page_cursor = i;
        if (ui_pointer_clicked(&menu->pointer, bounds)) {
            menu->page_cursor = i;
            clicked_row = true;
        }
    }
    if (!input_confirm_pressed() && !clicked_row) return GENERAL_MENU_ACTION_NONE;

    if (!saves->slots[menu->page_cursor].occupied) {
        snprintf(menu->message, sizeof menu->message,
                 "O espaço %d está vazio.", menu->page_cursor + 1);
        return GENERAL_MENU_ACTION_NONE;
    }
    if (!can_load) {
        snprintf(menu->message, sizeof menu->message,
                 "Não é possível carregar durante combates ou interações.");
        return GENERAL_MENU_ACTION_NONE;
    }
    menu->requested_slot = menu->page_cursor;
    return GENERAL_MENU_ACTION_LOAD;
}

bool general_menu_take_reorder(GeneralMenu *menu, int *from, int *to)
{
    if (!menu || menu->reorder_from < 0 || menu->reorder_to < 0) return false;
    if (from) *from = menu->reorder_from;
    if (to) *to = menu->reorder_to;
    menu->reorder_from = -1;
    menu->reorder_to = -1;
    return true;
}

GeneralMenuAction general_menu_update(GeneralMenu *menu, bool accept_input,
                                      Team *team, Inventory *inventory,
                                      const SaveStore *saves, bool can_save, bool can_load)
{
    if (!menu->open) return GENERAL_MENU_ACTION_NONE;
    ui_pointer_update(&menu->pointer, accept_input);
    if (!accept_input) return GENERAL_MENU_ACTION_NONE;

    switch (menu->page) {
        case GENERAL_MENU_PAGE_MAIN:
            return update_main(menu, can_save, can_load);
        case GENERAL_MENU_PAGE_TEAM:
            return update_team(menu, team, inventory);
        case GENERAL_MENU_PAGE_ITEMS:
            return update_items(menu, team, inventory);
        case GENERAL_MENU_PAGE_SAVE:
            return update_save_page(menu, can_save);
        case GENERAL_MENU_PAGE_LOAD:
            return update_load_page(menu, saves, can_load);
        case GENERAL_MENU_PAGE_OPTIONS:
            if (input_back_pressed() || IsKeyPressed(KEY_F1) ||
                ui_pointer_clicked(&menu->pointer, page_back_button)) {
                menu->page = GENERAL_MENU_PAGE_MAIN;
                menu->message[0] = '\0';
            }
            return GENERAL_MENU_ACTION_NONE;
        default:
            break;
    }
    return GENERAL_MENU_ACTION_NONE;
}

static void draw_money_badge(const UiTheme *ui, int money)
{
    Rectangle badge = {356, 68, 162, 34};
    DrawRectangleRounded(badge, 0.35f, 6, menu_row_focus);
    DrawRectangleRoundedLinesEx(badge, 0.35f, 6, 2, Fade(menu_orange, 0.75f));
    const char *text = TextFormat("Carteira: $ %d", money);
    int width = ui_measure_bold(ui, text, 16);
    ui_text_bold(ui, text, (int)(badge.x + (badge.width - width) * 0.5f),
                 (int)badge.y + 9, 16, menu_ink);
}

void general_menu_draw(const UiTheme *ui, const GeneralMenu *menu,
                       const Team *team, const Inventory *inventory,
                       const SaveStore *saves, bool can_save, bool can_load,
                       int money)
{
    if (!menu->open) return;
    DrawRectangle(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT, Fade((Color){10, 22, 16, 255}, 0.74f));
    ui_botanical_panel(ui, menu_panel);
    draw_money_badge(ui, money);
    switch (menu->page) {
        case GENERAL_MENU_PAGE_MAIN:
            draw_main_page(ui, menu);
            break;
        case GENERAL_MENU_PAGE_TEAM:
            draw_team_page(ui, menu, team);
            break;
        case GENERAL_MENU_PAGE_ITEMS:
            draw_items_page(ui, menu, team, inventory);
            break;
        case GENERAL_MENU_PAGE_OPTIONS:
            draw_stub_page(ui, menu);
            break;
        case GENERAL_MENU_PAGE_SAVE:
            draw_save_page(ui, menu, saves, false, can_save);
            break;
        case GENERAL_MENU_PAGE_LOAD:
            draw_save_page(ui, menu, saves, true, can_load);
            break;
        default:
            break;
    }
}
