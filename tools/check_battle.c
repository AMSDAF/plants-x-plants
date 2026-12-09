/* Valida atributos, fórmulas e regras compartilhadas do combate da campanha. */
#include "plant.h"
#include "plant_data.h"
#include "battle.h"
#include "ai.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check_logic_truth_tables(BattleState battle)
{
    const int expected[LOGIC_OPERATOR_COUNT][4] = {
        [LOGIC_AND] = {0, 0, 0, 1},
        [LOGIC_OR] = {0, 1, 1, 1},
        [LOGIC_XOR] = {0, 1, 1, 0}
    };
    Plant *own = &battle.player_team.plants[0];
    Plant *enemy = &battle.enemy_team.plants[0];
    for (int op = 0; op < LOGIC_OPERATOR_COUNT; op++) {
        LogicFormula formula = {LOGIC_OWN_LOW_HP, LOGIC_ENEMY_LOW_HP, op};
        for (int row = 0; row < 4; row++) {
            own->current_hp = row / 2 ? own->max_hp / 2 : own->max_hp / 2 + 1;
            enemy->current_hp = row % 2 ? enemy->max_hp / 2 : enemy->max_hp / 2 + 1;
            LogicEvaluation value = Battle_EvaluateFormula(&battle, 0, formula);
            assert(value.left == row / 2 && value.right == row % 2);
            assert(value.result == expected[op][row]);
        }
    }
}

/* Confere os contratos novos sem depender de sorteios de dano ou status. */
static void check_refreshed_rules(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_PEPPER));
    assert(Team_SelectSpecies(&player,1,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_ALOE));
    assert(Team_SelectSpecies(&enemy,1,SPECIES_SUNFLOWER));
    BattleState battle;
    Battle_Init(&battle,player,enemy);
    assert(battle.current_turn == 0);
    assert(Plant_HasStatus(&battle.player_team.plants[1],PLANT_STATUS_LUCK));
    assert(battle.boosted_move_indices[0][0] == -1);
    assert(Battle_CanUseMove(&battle,0,0,0));
    assert(Battle_GetMovePower(&battle,0,0) == player.plants[0].moves[0].power);
    battle.player_team.plants[0].current_hp = player.plants[0].max_hp / 2;
    assert(Battle_GetMovePower(&battle,0,0) == player.plants[0].moves[0].power);
    battle.player_team.plants[0].current_hp = player.plants[0].max_hp;
    battle.boosted_move_indices[0][0] = 0;
    assert(!Battle_CanUseMove(&battle,0,0,0));
    BattleState before = battle;
    assert(!Battle_ExecuteMove(&battle,0));
    assert(!Battle_ExecuteMove(&battle,2));
    assert(memcmp(&before,&battle,sizeof(before)) == 0);
    battle.formulas[0][1] = (LogicFormula){LOGIC_OWN_LOW_HP,LOGIC_ENEMY_LOW_HP,LOGIC_OR};
    battle.player_team.plants[1].current_hp = 1;
    assert(Battle_EvaluatePlantFormula(&battle,0,1,battle.formulas[0][1]).result);
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,battle.formulas[0][0]).result);
    int initial_attack = battle.player_team.plants[0].attack;
    for (int i = 0; i < 2; i++) {
        assert(Battle_ExecuteMove(&battle,1));
        assert(Battle_SwitchPlant(&battle,1-battle.enemy_team.active_index));
    }
    assert(battle.player_team.plants[0].attack ==
        (int)(battle.player_team.plants[0].moves[1].effect_cap*initial_attack+0.5f));
    assert(battle.player_team.plants[0].fruit_count == 1);
    assert(Battle_CanUseMove(&battle,0,0,2));
    before = battle;
    assert(!Battle_ExecuteMove(&battle,1));
    assert(memcmp(&before,&battle,sizeof(before)) == 0);
    assert(Battle_SwitchPlant(&battle,1));
    assert(battle.player_team.plants[0].attack == initial_attack);
    Team_Restore(&battle.player_team);
    for (int i = 0; i < battle.player_team.count; i++)
        assert(battle.player_team.plants[i].status_count ==
            (battle.player_team.plants[i].id == SPECIES_CLOVER ? 1 : 0));
    Battle_Init(&battle,enemy,player);
    assert(battle.current_turn == 1);
}

/* O recorde de dano soma golpes e status recebidos, mas nunca dano causado. */
static void check_damage_taken(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_ALOE));

    BattleState battle;
    Battle_Init(&battle,player,enemy);
    battle.current_turn = 1;
    battle.enemy_team.plants[0].moves[0].power = 10000;
    battle.enemy_team.plants[0].moves[0].accuracy = 100;
    int hp = battle.player_team.plants[0].current_hp;
    assert(Battle_ExecuteMove(&battle,0));
    int dealt = hp - battle.player_team.plants[0].current_hp;
    assert(dealt > 0 && battle.damage_taken == dealt);

    Battle_Init(&battle,player,enemy);
    battle.current_turn = 0;
    Plant_AddStatus(&battle.player_team.plants[0],PLANT_STATUS_PARALYZED,2,1.0f);
    Plant_AddStatus(&battle.player_team.plants[0],PLANT_STATUS_POISON,2,1.0f);
    hp = battle.player_team.plants[0].current_hp;
    assert(Battle_SkipParalyzedTurn(&battle));
    dealt = hp - battle.player_team.plants[0].current_hp;
    assert(dealt > 0 && battle.damage_taken == dealt);

    Battle_Init(&battle,player,enemy);
    battle.player_team.plants[0].moves[0].power = 10000;
    battle.player_team.plants[0].moves[0].accuracy = 100;
    assert(Battle_ExecuteMove(&battle,0));
    assert(battle.damage_taken == 0);
}

/* Condições de status, velocidade, ataque e defesa, além do bônus do operador E. */
static void check_logic_conditions(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_CACTUS));
    assert(Team_SelectSpecies(&player,1,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_ALOE));
    BattleState battle;
    Battle_Init(&battle,player,enemy);
    Plant *own = &battle.player_team.plants[0];
    Plant *rival = &battle.enemy_team.plants[0];
    LogicFormula status_formula = {LOGIC_OWN_LOW_HP,LOGIC_ENEMY_STATUS,LOGIC_AND};
    LogicFormula faster_formula = {LOGIC_OWN_LOW_HP,LOGIC_ENEMY_FASTER,LOGIC_OR};
    LogicFormula attack_formula = {LOGIC_OWN_LOW_HP,LOGIC_OWN_HIGHER_ATTACK,LOGIC_OR};
    LogicFormula defense_formula = {LOGIC_OWN_LOW_HP,LOGIC_OWN_HIGHER_DEFENSE,LOGIC_OR};
    assert(Battle_GetFormulaPowerBonus(LOGIC_AND) == 70);
    assert(Battle_GetFormulaPowerBonus(LOGIC_OR) == 45);
    assert(Battle_GetFormulaPowerBonus(LOGIC_XOR) == 55);

    own->current_hp = own->max_hp / 2;
    battle.boosted_move_indices[0][0] = 0;
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,status_formula).result);
    assert(Battle_GetPlantMovePower(&battle,0,0,0) == own->moves[0].power);

    const PlantStatusType harmful[] = {PLANT_STATUS_POISON, PLANT_STATUS_BURN,
        PLANT_STATUS_HOST, PLANT_STATUS_PARALYZED};
    for (size_t i = 0; i < sizeof(harmful)/sizeof(harmful[0]); i++) {
        assert(Plant_AddStatus(rival,harmful[i],2,1.0f));
        LogicEvaluation value = Battle_EvaluatePlantFormula(&battle,0,0,status_formula);
        assert(value.right && value.result);
        assert(Battle_GetPlantMovePower(&battle,0,0,0) == own->moves[0].power + 70);
        assert(Plant_RemoveStatus(rival,harmful[i]));
        assert(!Battle_EvaluatePlantFormula(&battle,0,0,status_formula).result);
        assert(Battle_GetPlantMovePower(&battle,0,0,0) == own->moves[0].power);
    }

    own->current_hp = own->max_hp;
    assert(rival->speed > own->speed);
    assert(Battle_EvaluatePlantFormula(&battle,0,0,faster_formula).right);
    rival->speed = own->speed;
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,faster_formula).right);
    rival->speed = own->speed - 1;
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,faster_formula).right);
    rival->speed = own->speed + 1;
    assert(Battle_EvaluatePlantFormula(&battle,0,0,faster_formula).right);

    own->attack = rival->attack;
    own->defense = rival->defense;
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,attack_formula).right);
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,defense_formula).right);
    own->attack = rival->attack + 1;
    own->defense = rival->defense + 1;
    assert(Battle_EvaluatePlantFormula(&battle,0,0,attack_formula).right);
    assert(Battle_EvaluatePlantFormula(&battle,0,0,defense_formula).right);
    own->attack = rival->attack - 1;
    own->defense = rival->defense - 1;
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,attack_formula).right);
    assert(!Battle_EvaluatePlantFormula(&battle,0,0,defense_formula).right);
}

/* Hospedeiro acompanha a afetada, mas some quando a planta que o aplicou cai. */
static void check_host_lifetime(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_ORCHID));
    assert(Team_SelectSpecies(&player,1,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_CACTUS));
    assert(Team_SelectSpecies(&enemy,1,SPECIES_CLOVER));
    BattleState battle;
    Battle_Init(&battle,player,enemy);
    int source = battle.player_team.active_index;
    int victim = battle.enemy_team.active_index;
    int source_side = -1, source_index = -1;
    assert(Battle_ApplyStatusFrom(&battle,0,source,1,victim,
                                  PLANT_STATUS_HOST,0,1.0f));
    assert(Plant_HasStatus(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST));
    assert(Plant_GetStatusSource(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST,
                                 &source_side,&source_index));
    assert(source_side == 0 && source_index == source);

    battle.current_turn = 1;
    assert(Battle_SwitchPlant(&battle,1-victim));
    assert(battle.enemy_team.active_index == 1-victim);
    assert(Plant_HasStatus(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST));

    battle.current_turn = 0;
    assert(Battle_SwitchPlant(&battle,1-source));
    assert(battle.player_team.active_index == 1-source);
    assert(Plant_HasStatus(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST));

    battle.enemy_team.plants[1-victim].current_hp = 0;
    Battle_CheckConditions(&battle);
    assert(Plant_HasStatus(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST));

    battle.player_team.plants[source].current_hp = 0;
    Battle_CheckConditions(&battle);
    assert(!Plant_HasStatus(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST));
    assert(!Plant_GetStatusSource(&battle.enemy_team.plants[victim],PLANT_STATUS_HOST,
                                  &source_side,&source_index));
}

/* Hospedeiro aplicado por uma Orquídea que cai na mesma ação não permanece no alvo. */
static void check_host_cleared_when_source_falls(void)
{
    int found = 0;
    for (unsigned int seed = 0; seed < 100 && !found; seed++) {
        Team player = {0}, enemy = {0};
        assert(Team_SelectSpecies(&player,0,SPECIES_ORCHID));
        assert(Team_SelectSpecies(&player,1,SPECIES_CLOVER));
        assert(Team_SelectSpecies(&enemy,0,SPECIES_SUNFLOWER));
        BattleState battle;
        Battle_Init(&battle,player,enemy);
        Plant *orchid = &battle.player_team.plants[0];
        orchid->current_hp = 1;
        orchid->moves[0].accuracy = 100;
        assert(Plant_AddStatus(orchid,PLANT_STATUS_POISON,0,1.0f));
        battle.current_turn = 0;
        srand(seed);
        assert(Battle_ExecuteMove(&battle,0));
        assert(!Plant_IsAlive(orchid));
        assert(!Plant_HasStatus(&battle.enemy_team.plants[0],PLANT_STATUS_HOST));
        if (strstr(battle.last_message,"Orquídea aplicou Hospedeiro.")) {
            found = 1;
            assert(strstr(battle.last_message,"Orquídea caiu e o Hospedeiro terminou."));
        }
    }
    assert(found);
    srand(1);
}

/* Sorte do Trevo dobra o erro adversário e nunca deixa a precisão abaixo de 35%. */
static void check_luck_accuracy(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_CACTUS));
    BattleState battle;
    Battle_Init(&battle,player,enemy);
    Plant *cactus = &battle.enemy_team.plants[0];
    cactus->moves[0].accuracy = 100;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 100);
    cactus->moves[0].accuracy = 90;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 80);
    cactus->moves[0].accuracy = 70;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 40);
    cactus->moves[0].accuracy = 60;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 35);
    cactus->moves[0].accuracy = 0;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 0);

    assert(Plant_RemoveStatus(&battle.player_team.plants[0],PLANT_STATUS_LUCK));
    cactus->moves[0].accuracy = 90;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 90);
    cactus->moves[0].accuracy = 60;
    assert(Battle_GetMoveAccuracy(&battle,1,0) == 60);
}

/* Regressões: não prende o último combatente nem gasta velocidade sem benefício. */
static void check_balance_fixes(void)
{
    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player,0,SPECIES_PEPPER));
    assert(Team_SelectSpecies(&player,1,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_ALOE));
    BattleState battle;
    Battle_Init(&battle,player,enemy);
    battle.boosted_move_indices[0][0] = 0;
    battle.formulas[0][0] = (LogicFormula){LOGIC_OWN_LOW_HP,LOGIC_OWN_RESERVE,LOGIC_AND};
    Plant *pepper = &battle.player_team.plants[0];
    pepper->attack = (int)(pepper->base_attack * pepper->moves[1].effect_cap + 0.5f);
    pepper->fruit_count = 0;
    assert(!Battle_CanUseMove(&battle,0,0,0));
    assert(Battle_CanSideSwitch(&battle,0,1));
    battle.player_team.plants[1].current_hp = 0;
    pepper->attack = pepper->base_attack;
    assert(!Battle_CanUseMove(&battle,0,0,0)); /* Crescer ainda é uma opção. */
    pepper->attack = (int)(pepper->base_attack * pepper->moves[1].effect_cap + 0.5f);
    assert(!Battle_CanUseMove(&battle,0,0,2)); /* Não cria fruto para destravar. */
    assert(Battle_CanUseMove(&battle,0,0,0));
    assert(Battle_GetMovePower(&battle,0,0) == pepper->moves[0].power);
    assert(Battle_ExecuteMove(&battle,0));
    assert(!battle.feedback.boosted && battle.feedback.hit);
    battle.current_turn = 0;
    pepper->fruit_count = 1;
    assert(!Battle_CanUseMove(&battle,0,0,0)); /* Há outro ataque disponível. */
    BattleState before = battle;
    assert(!Battle_ExecuteMove(&battle,0));
    assert(memcmp(&before,&battle,sizeof(battle)) == 0);

    player = (Team){0}; enemy = (Team){0};
    assert(Team_SelectSpecies(&player,0,SPECIES_CLOVER));
    assert(Team_SelectSpecies(&enemy,0,SPECIES_CACTUS));
    Battle_Init(&battle,player,enemy);
    int index = -1;
    assert(AI_GetActionForSide(&battle,0,&index) == AI_ACTION_MOVE && index != 2);
    assert(Team_SelectSpecies(&enemy,0,SPECIES_ORCHID));
    Battle_Init(&battle,player,enemy);
    /* A IA só usa o buff de velocidade quando ainda é mais lenta que o alvo. */
    battle.player_team.plants[0].speed = battle.enemy_team.plants[0].speed - 1;
    assert(AI_GetActionForSide(&battle,0,&index) == AI_ACTION_MOVE && index == 2);
    player = (Team){0};
    assert(Team_SelectSpecies(&player,0,SPECIES_POISON_IVY));
    Battle_Init(&battle,player,enemy);
    assert(AI_GetActionForSide(&battle,0,&index) == AI_ACTION_MOVE && index == 2);
    battle.player_team.plants[0].defense += 1;
    assert(AI_GetActionForSide(&battle,0,&index) == AI_ACTION_MOVE && index != 2);
}

static int total_experience(const Plant *plant)
{
    int total = plant->experience;
    for (int level = PLANT_MIN_LEVEL; level < plant->level; level++)
        total += Plant_GetExperienceToNextLevel(level);
    return total;
}

/* Confere níveis, curva de XP, recompensa e premiação após a derrota. */
static void check_level_progression(void)
{
    const SpeciesData *cactus = PlantData_GetSpecies(SPECIES_CACTUS);
    Plant plant = Plant_CreateFromSpecies(SPECIES_CACTUS);
    assert(plant.level == PLANT_MIN_LEVEL && plant.experience == 0);
    assert(plant.max_hp == cactus->base_hp && plant.attack == cactus->base_attack);

    assert(Plant_GetExperienceToNextLevel(1) == 1);
    assert(Plant_GetExperienceToNextLevel(2) == 8);
    assert(Plant_GetExperienceToNextLevel(3) == 27);
    assert(Plant_GetExperienceToNextLevel(PLANT_MAX_LEVEL) == 0);

    Plant_SetLevel(&plant, 10);
    assert(plant.level == 10 && plant.max_hp > cactus->base_hp);
    assert(plant.base_attack > cactus->base_attack && plant.attack == plant.base_attack);
    Plant_SetLevel(&plant, PLANT_MIN_LEVEL);
    assert(plant.max_hp == cactus->base_hp && plant.base_attack == cactus->base_attack);

    assert(Plant_AddExperience(&plant, 1) == 1);
    assert(plant.level == 2 && plant.experience == 0);
    assert(Plant_AddExperience(&plant, 8) == 1);
    assert(plant.level == 3 && plant.experience == 0);
    assert(Plant_AddExperience(&plant, 9) == 0);
    assert(plant.level == 3 && plant.experience == 9);
    assert(Plant_AddExperience(&plant, 2000000) > 0);
    assert(plant.level == PLANT_MAX_LEVEL && plant.experience == 0);
    assert(Plant_AddExperience(&plant, 1000) == 0);

    Plant defeated = Plant_CreateFromSpecies(SPECIES_ALOE);
    Plant_SetLevel(&defeated, ALOE_BOSS_LEVEL);
    int normal = Plant_GetExperienceReward(&defeated, 1.0f);
    int boss = Plant_GetExperienceReward(&defeated, BOSS_EXPERIENCE_MULTIPLIER);
    int expected_boss = (int)(PlantData_GetSpecies(SPECIES_ALOE)->base_experience *
                              ALOE_BOSS_LEVEL / 7.0 * BOSS_EXPERIENCE_MULTIPLIER);
    assert(normal == (int)(PlantData_GetSpecies(SPECIES_ALOE)->base_experience * ALOE_BOSS_LEVEL / 7.0));
    assert(boss == expected_boss);
    assert(normal > 0 && boss > normal);
    assert(Plant_GetExperienceReward(NULL, 1.0f) == 0);
    assert(Plant_GetExperienceReward(&defeated, 0) == 0);

    /* Dinheiro: valor da espécie × nível; Babosa $60 e Girassol $100. */
    Plant aloe_money = Plant_CreateFromSpecies(SPECIES_ALOE);
    Plant_SetLevel(&aloe_money, ALOE_BOSS_LEVEL);
    assert(Plant_GetMoneyReward(&aloe_money) == 60);
    Plant sunflower_money = Plant_CreateFromSpecies(SPECIES_SUNFLOWER);
    Plant_SetLevel(&sunflower_money, SUNFLOWER_BOSS_LEVEL);
    assert(Plant_GetMoneyReward(&sunflower_money) == 100);
    assert(Plant_GetMoneyReward(NULL) == 0);

    /* Uma planta no nível 1 que derrota a Babosa sobe conforme a curva de XP. */
    int expected_level = PLANT_MIN_LEVEL;
    int expected_experience = boss;
    while (expected_level < PLANT_MAX_LEVEL) {
        int needed = Plant_GetExperienceToNextLevel(expected_level);
        if (expected_experience < needed) break;
        expected_experience -= needed;
        expected_level++;
    }
    Plant trained = Plant_CreateFromSpecies(SPECIES_CLOVER);
    assert(trained.level == PLANT_MIN_LEVEL);
    assert(Plant_AddExperience(&trained, boss) == expected_level - PLANT_MIN_LEVEL);
    assert(trained.level == expected_level && trained.experience == expected_experience);

    /* A restauração de equipe preserva nível/XP e limpa apenas o estado de combate. */
    Team restored = {0};
    assert(Team_SelectSpecies(&restored, 0, SPECIES_CACTUS));
    assert(Plant_AddExperience(&restored.plants[0], 36) == 3);
    int restored_level = restored.plants[0].level;
    int restored_experience = restored.plants[0].experience;
    restored.plants[0].current_hp = 1;
    restored.plants[0].attack += 5;
    Team_Restore(&restored);
    assert(restored.plants[0].level == restored_level && restored_level == 4);
    assert(restored.plants[0].experience == restored_experience);
    assert(restored.plants[0].current_hp == restored.plants[0].max_hp);
    assert(restored.plants[0].attack == restored.plants[0].base_attack);

    Team player = {0}, enemy = {0};
    assert(Team_SelectSpecies(&player, 0, SPECIES_CACTUS));
    assert(Team_SelectSpecies(&enemy, 0, SPECIES_ALOE));
    Plant_SetLevel(&enemy.plants[0], ALOE_BOSS_LEVEL);
    BattleState battle;
    Battle_Init(&battle, player, enemy);
    battle.experience_multiplier = BOSS_EXPERIENCE_MULTIPLIER;
    battle.enemy_team.plants[0].current_hp = 0;
    int expected = Plant_GetExperienceReward(&enemy.plants[0], BOSS_EXPERIENCE_MULTIPLIER);
    int before = total_experience(&battle.player_team.plants[0]);
    Battle_CheckConditions(&battle);
    assert(battle.state == BATTLE_STATE_PLAYER_WIN);
    assert(total_experience(&battle.player_team.plants[0]) - before == expected);
    Plant snapshot = battle.player_team.plants[0];
    Battle_CheckConditions(&battle);
    assert(memcmp(&snapshot, &battle.player_team.plants[0], sizeof snapshot) == 0);
}

int main(void)
{
    check_balance_fixes();
    check_refreshed_rules();
    check_damage_taken();
    check_logic_conditions();
    check_host_lifetime();
    check_host_cleared_when_source_falls();
    check_luck_accuracy();
    /* Um guardião sozinho encerra a luta ao cair, sem pedir reserva. */
    for (int id = SPECIES_SUNFLOWER; id <= SPECIES_ALOE; id++) {
        Team players = {0}, boss = {0};
        Team_SelectSpecies(&players,0,SPECIES_CACTUS);
        Team_SelectSpecies(&players,1,SPECIES_CLOVER);
        Team_SelectSpecies(&players,2,SPECIES_PEPPER);
        Team_SelectSpecies(&boss,0,id);
        BattleState solo;
        Battle_Init(&solo,players,boss);
        assert(solo.enemy_team.count == 1 && solo.player_team.count == 3);
        solo.player_team.plants[0].moves[0].power = 10000;
        solo.player_team.plants[0].moves[0].accuracy = 100;
        /* A ordem depende da velocidade; este caso testa apenas o nocaute. */
        solo.current_turn = 0;
        assert(Battle_ExecuteMove(&solo,0));
        assert(solo.state == BATTLE_STATE_PLAYER_WIN);
        BattleState ended = solo;
        assert(!Battle_ExecuteMove(&solo,0) && !Battle_SwitchPlant(&solo,0));
        assert(memcmp(&ended,&solo,sizeof(solo)) == 0);
    }
    static const SpeciesId starters[STARTER_SPECIES_COUNT] = {
        SPECIES_CLOVER, SPECIES_POISON_IVY, SPECIES_PEPPER,
        SPECIES_CACTUS, SPECIES_ORCHID, SPECIES_CARNIVOROUS_PLANT
    };
    static const char *const names[STARTER_SPECIES_COUNT] = {
        "Trevo", "Hera Venenosa", "Pimenta", "Cacto", "Orquídea", "Planta Carnívora"
    };
    assert(SPECIES_COUNT == STARTER_SPECIES_COUNT + 2);
    assert(!PlantData_GetStarter(-1) && !PlantData_GetStarter(STARTER_SPECIES_COUNT));
    assert(!PlantData_GetSpecies((SpeciesId)-1) && !PlantData_GetSpecies(SPECIES_COUNT));
    for (int i = 0; i < STARTER_SPECIES_COUNT; i++) {
        const SpeciesData *starter = PlantData_GetStarter(i);
        assert(starter && starter->id == starters[i]);
        assert(strcmp(starter->name_pt, names[i]) == 0);
        assert(starter->id != SPECIES_SUNFLOWER && starter->id != SPECIES_ALOE);
        for (int previous = 0; previous < i; previous++)
            assert(starter->id != PlantData_GetStarter(previous)->id);
        /* Cada inicial pode entrar na equipe e usar os dois golpes contra um boss. */
        for (int move = 0; move < MAX_MOVES; move++) {
            if (starter->moves[move].effect != MOVE_EFFECT_DAMAGE) continue;
            Team player = {0}, enemy = {0};
            assert(Team_SelectSpecies(&player, 0, starter->id));
            assert(Team_SelectSpecies(&enemy, 0, SPECIES_ALOE));
            player.plants[0].moves[move].accuracy = 100;
            BattleState encounter;
            Battle_Init(&encounter, player, enemy);
            encounter.formulas[0][0] = (LogicFormula){LOGIC_OWN_LOW_HP, LOGIC_ENEMY_STATUS, LOGIC_OR};
            encounter.player_team.plants[0].current_hp = player.plants[0].max_hp / 2;
            encounter.player_team.plants[0].fruit_count = 1;
            /* A ordem depende da velocidade; este caso testa apenas o golpe. */
            encounter.current_turn = 0;
            assert(Battle_ExecuteMove(&encounter, move));
            assert(encounter.enemy_team.plants[0].current_hp < enemy.plants[0].current_hp);
        }
    }
    for (int id = 0; id < SPECIES_COUNT; id++) {
        const SpeciesData *data = PlantData_GetSpecies((SpeciesId)id);
        Plant plant = Plant_CreateFromSpecies(id);
        assert(plant.id == id && strcmp(plant.name_pt, data->name_pt) == 0);
        assert(plant.max_hp == data->base_hp && plant.current_hp == data->base_hp);
        assert(plant.attack == data->base_attack && plant.defense == data->base_defense);
        assert(plant.max_hp > 0 && plant.attack > 0 && plant.defense > 0);
        assert(plant.speed == data->base_speed);
        assert(data->base_money > 0);
        for (int i = 0; i < MAX_MOVES; i++) {
            assert(strcmp(plant.moves[i].name, data->moves[i].name) == 0);
            assert(plant.moves[i].power == data->moves[i].power);
            assert(plant.moves[i].accuracy == data->moves[i].accuracy);
            assert(plant.moves[i].name[0]);
            if (plant.moves[i].effect == MOVE_EFFECT_DAMAGE) assert(plant.moves[i].power > 0);
            else assert(plant.moves[i].effect_step > 0 && plant.moves[i].effect_cap > 0);
            assert(plant.moves[i].accuracy > 0 && plant.moves[i].accuracy <= 100);
            assert(plant.moves[i].critical_chance == data->moves[i].critical_chance);
            assert(plant.moves[i].priority == data->moves[i].priority);
        }
    }
    check_level_progression();
    Plant empty = {0}, invalid = Plant_CreateFromSpecies(-1);
    assert(memcmp(&empty, &invalid, sizeof(empty)) == 0);
    invalid = Plant_CreateFromSpecies(SPECIES_COUNT);
    assert(memcmp(&empty, &invalid, sizeof(empty)) == 0);
    Team team = {0};
    assert(Team_SelectSpecies(&team, 0, SPECIES_CACTUS));
    assert(Team_SelectSpecies(&team, 1, SPECIES_SUNFLOWER));
    Team before_team = team;
    assert(!Team_SelectSpecies(&team, 2, SPECIES_COUNT));
    assert(memcmp(&team, &before_team, sizeof(team)) == 0);
    BattleState battle;
    Battle_Init(&battle, team, team);
    check_logic_truth_tables(battle);
    assert(Battle_SwitchPlant(&battle, 1));
    assert(battle.current_turn == 1 && battle.player_team.active_index == 1);
    assert(Battle_SwitchPlant(&battle, 1));
    assert(battle.current_turn == 0 && battle.enemy_team.active_index == 1);
    Battle_Init(&battle, team, team);
    BattleState before = battle;
    assert(!Battle_ExecuteMove(&battle, -1));
    assert(!Battle_ExecuteMove(&battle, MAX_MOVES));
    assert(!Battle_SwitchPlant(&battle, 0));
    assert(!Battle_SwitchPlant(&battle, MAX_TEAM_SIZE));
    assert(memcmp(&battle, &before, sizeof(battle)) == 0);
    battle.boosted_move_indices[0][0] = 1;
    battle.player_team.plants[0].moves[0].power = 10000;
    battle.player_team.plants[0].moves[0].accuracy = 100;
    assert(Battle_ExecuteMove(&battle, 0));
    assert(battle.state == BATTLE_STATE_REPLACEMENT && battle.current_turn == 1);
    assert(battle.enemy_team.plants[0].current_hp == 0);
    before = battle;
    assert(!Battle_ExecuteMove(&battle, 0) && !Battle_SwitchPlant(&battle, 0));
    assert(memcmp(&battle, &before, sizeof(battle)) == 0);
    assert(AI_PlayTurn(&battle));
    assert(battle.state == BATTLE_STATE_ONGOING && battle.current_turn == 1);
    assert(battle.enemy_team.active_index == 1);
    assert(AI_PlayTurn(&battle) && battle.current_turn == 0);
    assert(Battle_ExecuteMove(&battle, 0));
    assert(battle.state == BATTLE_STATE_PLAYER_WIN);
    before = battle;
    assert(!Battle_ExecuteMove(&battle, 0) && !Battle_SwitchPlant(&battle, 1));
    assert(!AI_PlayTurn(&battle));
    assert(memcmp(&battle, &before, sizeof(battle)) == 0);
    Team_Restore(&battle.enemy_team);
    assert(battle.enemy_team.active_index == 0);
    for (int i = 0; i < battle.enemy_team.count; i++)
        assert(battle.enemy_team.plants[i].current_hp == battle.enemy_team.plants[i].max_hp);
    puts("PASS: 8 especies, 6 iniciais sem bosses, atributos/golpes, niveis/XP, precisao com Sorte, IDs invalidos, equipes, acoes invalidas, trocas, origem de Hospedeiro, derrota, substituicao pela IA, vitoria e restauracao.");
    return 0;
}
