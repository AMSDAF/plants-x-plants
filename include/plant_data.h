/*
 * plant_data.h
 * Declara o acesso aos dados das espécies e dos golpes.
 * Não depende da raylib.
 */
#ifndef PLANT_DATA_H
#define PLANT_DATA_H

#include "plant.h"

/* Elenco definitivo: seis iniciais e os bosses Girassol e Babosa. */
typedef enum {
    SPECIES_CACTUS = 0,
    SPECIES_SUNFLOWER = 1,
    SPECIES_ALOE,
    SPECIES_POISON_IVY,
    SPECIES_PEPPER,
    SPECIES_ORCHID,
    SPECIES_CLOVER,
    SPECIES_CARNIVOROUS_PLANT,
    SPECIES_COUNT
} SpeciesId;

#define PLAYABLE_SPECIES_COUNT 6
#define STARTER_SPECIES_COUNT PLAYABLE_SPECIES_COUNT

/* Níveis dos guardiões na campanha. */
#define ALOE_BOSS_LEVEL 6
#define SUNFLOWER_BOSS_LEVEL 10

// Estrutura para os dados base de uma espécie no catálogo
typedef struct {
    SpeciesId id;
    char name_pt[32];
    int base_hp;
    int base_attack;
    int base_defense;
    int base_speed;
    int base_experience; /* Valor da espécie usado no cálculo de XP. */
    int base_money;      /* Valor base multiplicado pelo nível ao premiar dinheiro. */
    Move moves[MAX_MOVES];
} SpeciesData;

// Função para obter os dados base de uma espécie pelo ID
const SpeciesData* PlantData_GetSpecies(SpeciesId id);
const SpeciesData* PlantData_GetPlayableSpecies(int index);

/* Ordem da seleção inicial, independente dos IDs e sem os bosses. */
const SpeciesData* PlantData_GetStarter(int index);

#endif
