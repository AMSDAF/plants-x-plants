/* Implementa o catálogo de itens, a mochila e os efeitos permitidos em plantas. */
#include "item.h"

#include <string.h>

static const ItemDefinition item_catalog[ITEM_COUNT] = {
    [ITEM_HEAL_SAP] = {
        .id = ITEM_HEAL_SAP,
        .name = "Seiva Curativa",
        .description = "Recupera 40 de vida de uma planta ferida.",
        .target = ITEM_TARGET_PLANT,
        .effect = ITEM_EFFECT_HEAL,
        .usable = true,
        .amount = 40,
    },
    [ITEM_CURE_HERB] = {
        .id = ITEM_CURE_HERB,
        .name = "Erva Medicinal",
        .description = "Remove veneno, queimadura, paralisia e efeitos negativos.",
        .target = ITEM_TARGET_PLANT,
        .effect = ITEM_EFFECT_CURE_NEGATIVE,
        .usable = true,
    },
    [ITEM_REVIVE_BUD] = {
        .id = ITEM_REVIVE_BUD,
        .name = "Broto Vital",
        .description = "Revive uma planta caída com metade da vida máxima.",
        .target = ITEM_TARGET_PLANT,
        .effect = ITEM_EFFECT_REVIVE,
        .usable = true,
        .amount = 50,
    },
    [ITEM_ATTACK_TONIC] = {
        .id = ITEM_ATTACK_TONIC,
        .name = "Tônico de Força",
        .description = "Aumenta o ataque de uma planta por 3 turnos.",
        .target = ITEM_TARGET_PLANT,
        .effect = ITEM_EFFECT_ADD_STATUS,
        .usable = true,
        .amount = 3,
        .status = PLANT_STATUS_ATTACK_BOOST,
        .status_value = PLANT_STATUS_DEFAULT_BUFF_MULTIPLIER,
    },
    [ITEM_KEY_SEED] = {
        .id = ITEM_KEY_SEED,
        .name = "Semente Antiga",
        .description = "Semente de história. Ainda não pode ser usada.",
        .target = ITEM_TARGET_NONE,
        .effect = ITEM_EFFECT_NONE,
        .usable = false,
    },
};

const ItemDefinition *Item_GetDefinition(ItemId id)
{
    if (id < 0 || id >= ITEM_COUNT) return NULL;
    return &item_catalog[id];
}

void Inventory_Clear(Inventory *inventory)
{
    if (!inventory) return;
    *inventory = (Inventory){0};
}

void Inventory_Init(Inventory *inventory)
{
    /* A partida começa sem itens; novos itens entram apenas por aquisição. */
    Inventory_Clear(inventory);
}

int Inventory_Add(Inventory *inventory, ItemId id, int quantity)
{
    if (!inventory || !Item_GetDefinition(id) || quantity <= 0 ||
        inventory->count < 0 || inventory->count > INVENTORY_CAPACITY)
        return 0;
    for (int i = 0; i < inventory->count; i++) {
        if (inventory->slots[i].item_id != id) continue;
        inventory->slots[i].quantity += quantity;
        return 1;
    }
    if (inventory->count >= INVENTORY_CAPACITY) return 0;
    inventory->slots[inventory->count++] = (InventorySlot){id, quantity};
    return 1;
}

int Inventory_Count(const Inventory *inventory, ItemId id)
{
    if (!inventory || inventory->count < 0 || inventory->count > INVENTORY_CAPACITY) return 0;
    for (int i = 0; i < inventory->count; i++)
        if (inventory->slots[i].item_id == id) return inventory->slots[i].quantity;
    return 0;
}

int Inventory_Remove(Inventory *inventory, ItemId id, int quantity)
{
    if (!inventory || quantity <= 0 || inventory->count < 0 ||
        inventory->count > INVENTORY_CAPACITY)
        return 0;
    for (int i = 0; i < inventory->count; i++) {
        InventorySlot *slot = &inventory->slots[i];
        if (slot->item_id != id) continue;
        if (slot->quantity < quantity) return 0;
        slot->quantity -= quantity;
        if (slot->quantity == 0) {
            for (int j = i; j + 1 < inventory->count; j++)
                inventory->slots[j] = inventory->slots[j + 1];
            inventory->count--;
            inventory->slots[inventory->count] = (InventorySlot){0};
        }
        return 1;
    }
    return 0;
}

static bool status_is_negative(PlantStatusType type)
{
    switch (type) {
        case PLANT_STATUS_POISON:
        case PLANT_STATUS_BURN:
        case PLANT_STATUS_PARALYZED:
        case PLANT_STATUS_HOST:
        case PLANT_STATUS_ATTACK_DOWN:
        case PLANT_STATUS_DEFENSE_DOWN:
        case PLANT_STATUS_SPEED_DOWN:
            return true;
        default:
            return false;
    }
}

static bool plant_has_negative_status(const Plant *plant)
{
    if (!plant || plant->status_count < 0 || plant->status_count > PLANT_STATUS_COUNT)
        return false;
    for (int i = 0; i < plant->status_count; i++)
        if (status_is_negative(plant->statuses[i].type)) return true;
    return false;
}

bool Item_NeedsPlantTarget(const ItemDefinition *item)
{
    return item && item->usable && item->target == ITEM_TARGET_PLANT;
}

bool Item_CanUseOnPlant(const ItemDefinition *item, const Plant *plant)
{
    if (!item || !plant || !item->usable || item->target != ITEM_TARGET_PLANT) return false;
    switch (item->effect) {
        case ITEM_EFFECT_HEAL:
            return Plant_IsAlive(plant) && plant->current_hp < plant->max_hp;
        case ITEM_EFFECT_CURE_NEGATIVE:
            return Plant_IsAlive(plant) && plant_has_negative_status(plant);
        case ITEM_EFFECT_REVIVE:
            return !Plant_IsAlive(plant);
        case ITEM_EFFECT_ADD_STATUS:
            return Plant_IsAlive(plant) && plant->status_count < PLANT_STATUS_COUNT &&
                   !Plant_HasStatus(plant, item->status);
        default:
            return false;
    }
}

bool Item_TeamHasTarget(const ItemDefinition *item, const Team *team)
{
    if (!item || !team || team->count < 0 || team->count > MAX_TEAM_SIZE) return false;
    for (int i = 0; i < team->count; i++)
        if (Item_CanUseOnPlant(item, &team->plants[i])) return true;
    return false;
}

bool Item_UseOnPlant(const ItemDefinition *item, Plant *plant)
{
    if (!Item_CanUseOnPlant(item, plant)) return false;
    switch (item->effect) {
        case ITEM_EFFECT_HEAL:
            plant->current_hp += item->amount;
            if (plant->current_hp > plant->max_hp) plant->current_hp = plant->max_hp;
            return true;
        case ITEM_EFFECT_CURE_NEGATIVE:
            for (int i = 0; i < plant->status_count;) {
                PlantStatusType type = plant->statuses[i].type;
                if (!status_is_negative(type)) {
                    i++;
                    continue;
                }
                Plant_RemoveStatus(plant, type);
            }
            return true;
        case ITEM_EFFECT_REVIVE: {
            int restored = plant->max_hp * item->amount / 100;
            if (restored < 1) restored = 1;
            plant->current_hp = restored;
            return true;
        }
        case ITEM_EFFECT_ADD_STATUS:
            return Plant_AddStatus(plant, item->status, item->amount, item->status_value) != 0;
        default:
            return false;
    }
}
