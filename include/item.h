/* Define itens, inventário e efeitos aplicáveis às plantas, sem depender da raylib. */
#ifndef ITEM_H
#define ITEM_H

#include <stdbool.h>
#include "plant.h"

#define INVENTORY_CAPACITY 12
#define ITEM_NAME_CAPACITY 40
#define ITEM_DESCRIPTION_CAPACITY 96

typedef enum {
    ITEM_HEAL_SAP,
    ITEM_CURE_HERB,
    ITEM_REVIVE_BUD,
    ITEM_ATTACK_TONIC,
    ITEM_KEY_SEED,
    ITEM_COUNT
} ItemId;

typedef enum {
    ITEM_TARGET_NONE,
    ITEM_TARGET_PLANT
} ItemTarget;

typedef enum {
    ITEM_EFFECT_NONE,
    ITEM_EFFECT_HEAL,
    ITEM_EFFECT_CURE_NEGATIVE,
    ITEM_EFFECT_REVIVE,
    ITEM_EFFECT_ADD_STATUS
} ItemEffect;

typedef struct {
    ItemId id;
    const char *name;
    const char *description;
    ItemTarget target;
    ItemEffect effect;
    bool usable;
    int amount;              /* Vida recuperada, porcentagem de reviver ou turnos do efeito. */
    PlantStatusType status;  /* Usado apenas por ITEM_EFFECT_ADD_STATUS. */
    float status_value;      /* Multiplicador do efeito adicionado. */
} ItemDefinition;

typedef struct {
    ItemId item_id;
    int quantity;
} InventorySlot;

typedef struct {
    InventorySlot slots[INVENTORY_CAPACITY];
    int count;
} Inventory;

const ItemDefinition *Item_GetDefinition(ItemId id);

/* Preenche a mochila inicial da nova partida (vazia; itens entram por aquisição). */
void Inventory_Init(Inventory *inventory);
void Inventory_Clear(Inventory *inventory);
int Inventory_Add(Inventory *inventory, ItemId id, int quantity);
int Inventory_Count(const Inventory *inventory, ItemId id);
int Inventory_Remove(Inventory *inventory, ItemId id, int quantity);

/* Regras de uso: a interface apenas consulta e chama a aplicação. */
bool Item_NeedsPlantTarget(const ItemDefinition *item);
bool Item_CanUseOnPlant(const ItemDefinition *item, const Plant *plant);
bool Item_TeamHasTarget(const ItemDefinition *item, const Team *team);
bool Item_UseOnPlant(const ItemDefinition *item, Plant *plant);

#endif /* ITEM_H */
