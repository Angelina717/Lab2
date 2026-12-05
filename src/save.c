#define _CRT_SECURE_NO_WARNINGS
#include "save.h"
#include <stdio.h>
#include <string.h>

/* Функция вычисления контрольной суммы (хэш) */
static unsigned long calc_checksum(const Player* p)
{
    unsigned long hash = 5381;
    int c;

    /* Хэшируем имя */
    char* str = (char*)p->name;
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
    }

    /* Хэшируем основные статы */
    hash = ((hash << 5) + hash) + p->gold;
    hash = ((hash << 5) + hash) + p->hp;
    hash = ((hash << 5) + hash) + p->max_hp;
    hash = ((hash << 5) + hash) + p->attack;
    hash = ((hash << 5) + hash) + p->defense;

    return hash;
}

int save_player(const Player* p, const char* filename)
{
    if (!p || !filename) return 0;

    FILE* f = fopen(filename, "w");
    if (!f) {
        printf("[!] Ошибка: Не удалось открыть файл %s для записи.\n", filename);
        return 0;
    }

    /* Основные статы */
    fprintf(f, "NAME %s\n", p->name);
    fprintf(f, "STATS %d %d %d %d %d %d %d %d\n",
        p->hp, p->max_hp, p->stamina, p->max_stamina,
        p->gold, p->attack, p->defense, p->day);
    fprintf(f, "TIME %d\n", p->hour);

    /*Инвентарь */
    fprintf(f, "INV");
    for (int i = 0; i < INVENTORY_SIZE; i++) {
        fprintf(f, " %d", p->inventory[i]);
    }
    fprintf(f, "\n");

    /* Статистика (ЛР7) */
    fprintf(f, "PLAYSTATS %d %d %d %d %d %d %.2f %.2f\n",
        p->stats.total_steps, p->stats.resources_gathered,
        p->stats.monsters_killed, p->stats.max_floor_reached,
        p->stats.max_damage_dealt, p->stats.max_damage_taken,
        p->stats.min_floor_time, p->stats.total_play_time);

    /*Контрольная сумма (Анти-чит) */
    unsigned long checksum = calc_checksum(p);
    fprintf(f, "CHECKSUM %lu\n", checksum);

    fclose(f);
    printf("[+] Игра успешно сохранена в %s.\n", filename);
    return 1;
}

int load_player(Player* p, const char* filename)
{
    if (!p || !filename) return 0;

    FILE* f = fopen(filename, "r");
    if (!f) {
        printf("[!] Ошибка: Файл сохранения %s не найден.\n", filename);
        return 0;
    }

    Player temp;
    memset(&temp, 0, sizeof(Player));
    unsigned long saved_checksum = 0;
    char key[MAX_NAME_LEN];
    int read_ok = 1;

    while (fscanf(f, "%31s", key) == 1) {
        if (strcmp(key, "NAME") == 0) {
            fscanf(f, "%32s", temp.name);
        }
        else if (strcmp(key, "STATS") == 0) {
            fscanf(f, "%d %d %d %d %d %d %d %d",
                &temp.hp, &temp.max_hp, &temp.stamina, &temp.max_stamina,
                &temp.gold, &temp.attack, &temp.defense, &temp.day);
        }
        else if (strcmp(key, "TIME") == 0) {
            fscanf(f, "%d", &temp.hour);
        }
        else if (strcmp(key, "INV") == 0) {
            for (int i = 0; i < INVENTORY_SIZE; i++) {
                fscanf(f, "%d", &temp.inventory[i]);
            }
        }
        else if (strcmp(key, "PLAYSTATS") == 0) {
            fscanf(f, "%d %d %d %d %d %d %lf %lf",
                &temp.stats.total_steps, &temp.stats.resources_gathered,
                &temp.stats.monsters_killed, &temp.stats.max_floor_reached,
                &temp.stats.max_damage_dealt, &temp.stats.max_damage_taken,
                &temp.stats.min_floor_time, &temp.stats.total_play_time);
        }
        else if (strcmp(key, "CHECKSUM") == 0) {
            fscanf(f, "%lu", &saved_checksum);
        }
        else {
            read_ok = 0; /* Неизвестный ключ */
            break;
        }
    }
    fclose(f);

    if (!read_ok) {
        printf("[!] Ошибка: Файл сохранения поврежден или имеет неверный формат.\n");
        return 0;
    }

    /* Проверка контрольной суммы (Вариант 4) */
    unsigned long calc_sum = calc_checksum(&temp);
    if (calc_sum != saved_checksum) {
        printf("\n!!! ВНИМАНИЕ !!!\n");
        printf("Файл сохранения был изменен читером!\n");
        printf("Загрузка заблокирована.\n");
        return 0;
    }

    /* Копируем данные, если всё ок */
    memcpy(p, &temp, sizeof(Player));
    printf("[+] Персонаж %s успешно загружен.\n", p->name);
    return 1;
}
