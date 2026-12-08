#define _CRT_SECURE_NO_WARNINGS
#include "entity.h"
#include "utils.h"
#include "player.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Вспомогательные  */

static int clamp_int(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int scaled(int base, int floor_num)
{
    double v = (double)base;
    for (int i = 1; i < floor_num; i++) v *= ENTITY_LEVEL_MULT;
    return (int)(v + 0.5);
}

static int cell_is_free_for_entity(const Map* m, int x, int y)
{
    return (x > 0 && x < m->w - 1 && y > 0 && y < m->h - 1 &&
        m->cells[y][x] == CH_FLOOR);
}

/* Генерация  */

EntityArray* entities_generate(const Map* m, int player_x, int player_y,
    int floor_num, int* placed)
{
    if (!m || !placed) return NULL;
    *placed = 0;

    EntityArray* arr = (EntityArray*)calloc(1, sizeof(EntityArray));
    if (!arr) { printf("[!] Нет памяти под EntityArray.\n"); return NULL; }

    int area = (m->w - 2) * (m->h - 2);
    if (area < 1) area = 1;
    int wanted = area * ENTITY_DENSITY_PERCENT / 100;
    if (wanted < 3) wanted = 3;

    arr->data = (Entity*)calloc((size_t)wanted, sizeof(Entity));
    if (!arr->data) {
        printf("[!] Нет памяти под массив сущностей.\n");
        free(arr);
        return NULL;
    }
    arr->count = 0;

    int attempt = 0, max_attempts = wanted * 40;
    while (arr->count < wanted && attempt < max_attempts) {
        attempt++;
        int x = 1 + rand() % (m->w - 2);
        int y = 1 + rand() % (m->h - 2);
        if (!cell_is_free_for_entity(m, x, y)) continue;
        if (x == player_x && y == player_y) continue;

        /* не ставим сущность поверх другой */
        int busy = 0;
        for (int i = 0; i < arr->count; i++)
            if (arr->data[i].is_alive && arr->data[i].x == x && arr->data[i].y == y) {
                busy = 1; break;
            }
        if (busy) continue;

        Entity e;
        memset(&e, 0, sizeof(e));
        e.x = x; e.y = y; e.is_alive = 1;

        int roll = rand() % 100;
        if (roll < 35) {
            e.type = ENT_TREE;
            e.symbol = CH_TREE;
            e.max_hp = scaled(20, floor_num);
            e.hp = e.max_hp;
            e.drop_item_id = ITEM_WOOD;
            arr->trees_total++;
        }
        else if (roll < 60) {
            e.type = ENT_ROCK;
            e.symbol = CH_ROCK;
            e.max_hp = scaled(30, floor_num);
            e.hp = e.max_hp;
            e.defense = 3;
            e.drop_item_id = ITEM_STONE;
            arr->trees_total++;
        }
        else if (roll < 75) {
            e.type = ENT_HEAL;
            e.symbol = CH_HEAL;
            e.max_hp = 1; e.hp = 1;
            e.drop_item_id = ITEM_EMPTY;
        }
        else {
            e.type = ENT_MONSTER;
            e.symbol = CH_MONSTER;
            e.max_hp = scaled(30, floor_num);
            e.hp = e.max_hp;
            e.attack = scaled(6, floor_num);
            e.defense = scaled(2, floor_num);
            e.drop_item_id = (rand() % 2) ? ITEM_POTION : ITEM_APPLE;
            e.gold_reward = scaled(MONSTER_GOLD_BASE, floor_num) + rand() % (MONSTER_GOLD_BASE + 1);
            e.stun_chance = clamp_int(MONSTER_BASE_STUN + floor_num, 0, 60);
            e.bleed_chance = clamp_int(MONSTER_BASE_BLEED + floor_num, 0, 60);
            arr->monsters_total++;
        }

        arr->data[arr->count++] = e;
        (*placed)++;
    }

    printf("Сгенерировано сущностей: %d (деревьев/камней: %d, монстров: %d).\n",
        arr->count, arr->trees_total, arr->monsters_total);
    return arr;
}

void entities_destroy(EntityArray** arr)
{
    if (!arr || !*arr) return;
    if ((*arr)->data) {
        printf("Память массива сущностей по адресу %p освобождена\n", (void*)(*arr)->data);
        free((*arr)->data);
    }
    free(*arr);
    *arr = NULL;
}

Entity* entity_at(EntityArray* arr, int x, int y)
{
    if (!arr) return NULL;
    for (int i = 0; i < arr->count; i++)
        if (arr->data[i].is_alive && arr->data[i].x == x && arr->data[i].y == y)
            return &arr->data[i];
    return NULL;
}

/*  Отрисовка  */

void entities_print_overlay(const EntityArray* arr, const Map* m,
    int hx, int hy, int use_fog)
{
    if (!m) return;
    printf("\n");
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++) {
            char ch = m->cells[y][x];
            int vis = !use_fog || ((x - hx) * (x - hx) + (y - hy) * (y - hy) <= FOG_RADIUS * FOG_RADIUS);
            if (!vis) { putchar(CH_FOG); continue; }
            if (x == hx && y == hy) { putchar(CH_HERO); continue; }

            Entity* e = NULL;
            if (arr)
                for (int i = 0; i < arr->count; i++)
                    if (arr->data[i].is_alive && arr->data[i].x == x && arr->data[i].y == y) {
                        e = &arr->data[i]; break;
                    }

            if (e) putchar(e->symbol);
            else   putchar(ch);
        }
        putchar('\n');
    }
    printf("\n");
}

/*  Боевые формулы */

static int calc_damage(int atk, int def)
{
    int dmg = atk - def / 2;
    return dmg < MIN_DAMAGE ? MIN_DAMAGE : dmg;
}

/* Монстр накладывает эффекты на игрока */
static void monster_hits_player(Player* p, Entity* mon, char* msg, size_t sz) {
    if (mon->stun_chance > 0 && rand() % 100 < mon->stun_chance) {
        p->stunned = 1;
        strncat(msg, " Оглушение!", sz - strlen(msg) - 1);
    }
    if (mon->bleed_chance > 0 && rand() % 100 < mon->bleed_chance) {
        p->buff.type = STATUS_BLEEDING;
        p->buff.turns = BLEED_DURATION;

        /* Безопасный расчет силы кровотечения (минимум 1) */
        p->buff.power = mon->attack * BLEED_PERCENT / 100;
        if (p->buff.power < 1) p->buff.power = 1;

        strncat(msg, " Кровотечение!", sz - strlen(msg) - 1);
    }
}


/* Герой накладывает эффекты на монстра (только кровотечение) */
static int player_hits_monster(Player* p, char* msg, size_t sz) {
    if (rand() % 100 < BLEED_CHANCE) {
        strncat(msg, " Кровотечение!", sz - strlen(msg) - 1);
        return 1; /* Сработало */
    }
    return 0; /* Не сработало */
}

static void kill_monster(EntityArray* arr, Entity* mon, Player* p, char* ev) {
    mon->is_alive = 0;
    arr->monsters_killed++;
    p->stats.monsters_killed++;
    p->gold += mon->gold_reward;

    int slot = 0;
    while (slot < INVENTORY_SIZE && p->inventory[slot] != ITEM_EMPTY) slot++;

    if (slot < INVENTORY_SIZE && rand() % 100 < MONSTER_DROP_CHANCE) {
        p->inventory[slot] = mon->drop_item_id;
        char tmp[64];
        sprintf(tmp, " +%d золота, лут: %s.", mon->gold_reward, get_item_name(mon->drop_item_id));
        strncat(ev, tmp, 255 - strlen(ev));
    }
    else {
        char tmp[64];
        sprintf(tmp, " +%d золота.", mon->gold_reward);
        strncat(ev, tmp, 255 - strlen(ev));
    }
}

/*  Добыча ресурсов и аптечки */
static int interact_resource(EntityArray* arr, Entity* e, Player* p,
    char* last_event, size_t ev_size)
{
    int dmg = calc_damage(p->attack, e->defense);
    e->hp -= dmg;

    char buf[MAX_LINE_LEN];
    snprintf(buf, sizeof(buf),
        "Вы %s объект на %d ед. (осталось прочности: %d).",
        (e->type == ENT_TREE) ? "рубите" : "долбите",
        dmg, e->hp > 0 ? e->hp : 0);
    strncpy(last_event, buf, ev_size - 1);
    last_event[ev_size - 1] = '\0';

    if (e->hp > 0) return 1;

    e->is_alive = 0;
    if (e->type == ENT_TREE || e->type == ENT_ROCK) {
        arr->trees_destroyed++;
        p->stats.resources_gathered++;
    }

    int slot = -1;
    for (int i = 0; i < INVENTORY_SIZE; i++)
        if (p->inventory[i] == ITEM_EMPTY) { slot = i; break; }

    /* пытаемся положить дроп в инвентарь */
    if (slot == -1) {
        strncat(last_event, " Рюкзак полон! Ресурс потерян.", ev_size - strlen(last_event) - 1);
    }
    else {
        p->inventory[slot] = e->drop_item_id;
        char add[MAX_NAME_LEN + 48];
        snprintf(add, sizeof(add), " Получено: %s!", get_item_name(e->drop_item_id));
        strncat(last_event, add, ev_size - strlen(last_event) - 1);
    }
    return 1;
}

static int interact_heal(EntityArray* arr, Entity* e, Player* p,
    char* last_event, size_t ev_size)
{
    (void)arr;
    p->stats.resources_gathered++;
    int hp_before = p->hp, st_before = p->stamina;
    p->hp = clamp_int(p->hp + HEAL_HP_RESTORE, 0, p->max_hp);
    p->stamina = clamp_int(p->stamina + HEAL_STAMINA_RESTORE, 0, p->max_stamina);
    e->is_alive = 0;

    snprintf(last_event, ev_size,
        "Вы подобрали дар природы: +%d HP, +%d выносливости.",
        p->hp - hp_before, p->stamina - st_before);
    return 1;
}

/*  Пошаговый бой  */
int entity_fight(EntityArray* arr, Entity* mon, Player* p,
    char* last_event, size_t ev_size)
{
    if (!mon || !mon->is_alive) return 1;

    /* Сбрасываем флаг оглушения (оно действует 1 такт) */
    int player_was_stunned = p->stunned;
    p->stunned = 0;

    /*  УДАР ГЕРОЯ */
    if (!player_was_stunned) {
        int hero_dmg = calc_damage(p->attack, mon->defense);
        mon->hp -= hero_dmg;
        p->stats.max_damage_dealt = hero_dmg;
        if (mon->hp < 0) mon->hp = 0;

        snprintf(last_event, ev_size, "Вы бьёте монстра на %d урона! (У монстра осталось %d HP).", hero_dmg, mon->hp);
    }
    else {
        snprintf(last_event, ev_size, "Вы оглушены и пропускаете удар!");
    }

    /* Проверяем, не умер ли монстр от удара */
    if (mon->hp <= 0) {
        mon->is_alive = 0;
        arr->monsters_killed++;
        p->stats.monsters_killed++;
        p->gold += mon->gold_reward;

        int slot = -1;
        for (int i = 0; i < INVENTORY_SIZE; i++)
            if (p->inventory[i] == ITEM_EMPTY) { slot = i; break; }

        int drop_ok = (rand() % 100 < MONSTER_DROP_CHANCE) && slot >= 0;
        if (drop_ok) {
            p->inventory[slot] = mon->drop_item_id;
            char tail[128];
            snprintf(tail, sizeof(tail), " Монстр повержен! +%d золота, трофей: %s.", mon->gold_reward, get_item_name(mon->drop_item_id));
            strncat(last_event, tail, ev_size - strlen(last_event) - 1);
        }
        else {
            char tail[128];
            snprintf(tail, sizeof(tail), " Монстр повержен! +%d золота.", mon->gold_reward);
            strncat(last_event, tail, ev_size - strlen(last_event) - 1);
        }
        return 1; /* Бой окончен победой */
    }

    /*  ЭФФЕКТЫ ОТ ГЕРОЯ (кровотечение)  */
    char effect_msg[MAX_LINE_LEN] = { 0 };
    try_apply_effects(p, mon, 0, BLEED_CHANCE, p->attack, 0, effect_msg, sizeof(effect_msg));
    if (strlen(effect_msg) > 0) {
        strncat(last_event, effect_msg, ev_size - strlen(last_event) - 1);

        /* Кровотечение монстра наносит доп. урон */
        int bleed = p->attack * BLEED_PERCENT / 100;
        if (bleed < 1) bleed = 1;
        mon->hp -= bleed;
        if (mon->hp < 0) mon->hp = 0;
        char b_msg[64];
        snprintf(b_msg, sizeof(b_msg), " (Кровотечение: -%d HP).", bleed);
        strncat(last_event, b_msg, ev_size - strlen(last_event) - 1);

        if (mon->hp <= 0) {
            mon->is_alive = 0;
            arr->monsters_killed++;
            p->stats.monsters_killed++;
            p->gold += mon->gold_reward;
            strncat(last_event, " Монстр истёк кровью и погиб!", ev_size - strlen(last_event) - 1);
            return 1;
        }
    }

    /*  ОТВЕТНЫЙ УДАР МОНСТРА*/
    if (mon->hp > 0) {
        int mon_dmg = calc_damage(mon->attack, p->defense);
        p->hp -= mon_dmg;
        p->stats.max_damage_taken = mon_dmg;
        if (p->hp < 0) p->hp = 0;

        char tail[128];
        snprintf(tail, sizeof(tail), " Монстр бьёт в ответ: %d урона.", mon_dmg);
        strncat(last_event, tail, ev_size - strlen(last_event) - 1);

        char mon_eff[MAX_LINE_LEN] = { 0 };
        try_apply_effects(p, mon, mon->stun_chance, mon->bleed_chance, mon->attack, 1, mon_eff, sizeof(mon_eff));
        if (strlen(mon_eff) > 0) {
            strncat(last_event, mon_eff, ev_size - strlen(last_event) - 1);
        }
    }

    if (p->hp <= 0) {
        snprintf(last_event, ev_size, "Вы погибли в бою!");
        return 0;
    } return 0; /* Герой погиб */
    return 1;
}

/*  Основное взаимодействие  */
int entity_interact(EntityArray* arr, Player* p, const Map* m,
    int target_x, int target_y,
    char* last_event, size_t ev_size)
{
    (void)m;
    if (!arr || !p || !last_event || ev_size == 0) return 0;

    Entity* e = entity_at(arr, target_x, target_y);
    if (!e) return 0;

    if (p->stamina < INTERACT_STAMINA_COST) {
        snprintf(last_event, ev_size, "Не хватает выносливости на действие (нужно %d).", INTERACT_STAMINA_COST);
        return 0;
    }
    p->stamina -= INTERACT_STAMINA_COST;
    if (p->stamina < 0) p->stamina = 0;

    int result = 0;
    switch (e->type) {
    case ENT_TREE:
    case ENT_ROCK:
        result = interact_resource(arr, e, p, last_event, ev_size);
        break;
    case ENT_HEAL:
        result = interact_heal(arr, e, p, last_event, ev_size);
        break;
    case ENT_MONSTER:
        result = entity_fight(arr, e, p, last_event, ev_size);
        break;
    default:
        return 0;
    }

    if (p->hp <= 0) {
        snprintf(last_event, ev_size, "Вы погибли в бою!");
        return 0;
    }
    return result;
}
