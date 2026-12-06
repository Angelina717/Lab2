#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <locale.h>
#include <string.h>
#include <ctype.h> /* Для toupper() */

#include "common.h"
#include "player.h"
#include "map.h"          
#include "utils.h"
#include "save.h"

/*  Меню  */
static void print_menu(const Player* p, int day, int hour)
{
     printf("\n===== Весёлый фермер (ЛР7, вариант 4) =====\n");
     if (p) {
         printf("Фермер: %s | HP %d/%d | Атака: %d | Защита: %d | Золото: %d\n",
             p->name, p->hp, p->max_hp, p->attack, p->defense, p->gold);
         printf("Время: День %d, %02d:00\n", p->day, p->hour);
     }
     else {
         printf("Фермер: не создан\n");
     }
    printf("--------------------------\n");
    printf("[%d]  Создать персонажа\n", MENU_CREATE_PLAYER);
    printf("[%d]  Карточка персонажа\n", MENU_SHOW_CARD);
    printf("[%d]  Посмотреть на часы\n", MENU_CLOCK);
    printf("[%d]  Пропустить время (Ждать)\n", MENU_PASS_TIME);
    printf("[%d]  Отдых (Лечь спать)\n", MENU_REST);
    printf("[%d]  Посмотреть инвентарь\n", MENU_INVENTORY);
    printf("[%d]  Положить предмет\n", MENU_PUT_ITEM);
    printf("[%d]  Выбросить предмет\n", MENU_DROP_ITEM);
    printf("[%d]  Очистка от мусора\n", MENU_CLEAR_TRASH);
    printf("[%d] Поиск предмета по названию\n", MENU_FIND_ITEM);
    printf("[%d] Записать дневник\n", MENU_DIARY);
    printf("[%d] Проверить рецепты крафта\n", MENU_CRAFT);
    printf("[%d] Отправиться в приключение\n", MENU_ADVENTURE);
    printf("--------------------------\n");
    /* Меняем цифры на буквы для этих трех пунктов */
    printf("[S]  Сохранить персонажа\n");
    printf("[L]  Загрузить персонажа\n");
    printf("[P]  Показать статистику\n");
    printf("[%d]  Выход\n", MENU_EXIT);
    printf("Выберите пункт: ");
}

/* Функция вывода статистики */
static void print_stats(const Player* p)
{
    if (!p) { printf("Нет персонажа.\n"); return; }
    printf("\n--- СТАТИСТИКА: %s ---\n", p->name);
    printf("Шагов сделано:          %d\n", p->stats.total_steps);
    printf("Ресурсов добыто:        %d\n", p->stats.resources_gathered);
    printf("Монстров убито:         %d\n", p->stats.monsters_killed);
    printf("Макс. этаж:             %d\n", p->stats.max_floor_reached);
    printf("Макс. нанесенный урон:  %d\n", p->stats.max_damage_dealt);
    printf("Макс. полученный урон:  %d\n", p->stats.max_damage_taken);
    printf("Рекорд скорости этажа:  %.2f сек\n", p->stats.min_floor_time);
     
    /* Считаем время прямо сейчас (сохраненное время + текущая сессия) */
    double current_session_time = difftime(time(NULL), session_start);
    double total_time = p->stats.total_play_time + current_session_time;
     
    int total_mins = (int)(total_time / 60);
    int total_secs = (int)total_time % 60;
    printf("Всего в игре:           %d мин. %d сек. (всего %.0f сек)\n",
        total_mins, total_secs, total_time);
    printf("--------------------------\n");
}

static int require_player(const Player* p)
{
    if (!p) { printf("[!] Сначала создайте персонажа.\n"); return 0; }
    return 1;
}

int main(int argc, char* argv[])
{
    setlocale(LC_ALL, "Russian");
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    srand((unsigned)time(NULL));

    load_items_from_file();

    Player* player = NULL;
    int choice = -1;

    /* Засекаем время до загрузки (чтобы не потерять секунды) */
    time_t session_start = time(NULL);
     
     /* ЛР7: Обработка аргументов командной строки */
     if (argc > 1) {
         player = player_create();
         if (!load_player(player, argv[1])) {
             player_destroy(&player);
         }
         else {
             printf("Автозагрузка профиля из %s прошла успешно.\n", argv[1]);
             session_start = time(NULL); /* Сбрасываем таймер после загрузки */
         }
     }
     
    while (choice != MENU_EXIT) {
        print_menu(player);

        /* Считываем строку, чтобы можно было вводить и цифры, и буквы */
        char input[16];
        if (scanf("%15s", input) != 1) {
            clear_input();
            continue;
        }
        clear_input();

        /* Если введена буква, преобразуем её в нужный код меню */
        char c = toupper(input[0]);
        if (c == 'S') choice = MENU_SAVE;
        else if (c == 'L') choice = MENU_LOAD;
        else if (c == 'P') choice = MENU_STATS;
        else {
            /* Иначе пытаемся преобразовать в число */
            if (sscanf(input, "%d", &choice) != 1) {
                printf("Ошибка ввода! Введите число или букву.\n");
                choice = -1;
                continue;
            }
        }

        switch (choice) {
        case MENU_EXIT:
            printf("Выход из игры.\n");
            break;

        case MENU_CREATE_PLAYER:
            if (player) {
                char ans[8];
                read_line("Персонаж уже существует. Удалить? (yes/no): ", ans, sizeof(ans));
                if (ans[0] != 'y' && ans[0] != 'Y') { printf("Отмена.\n"); break; }
                player_destroy(&player);
            }
            player = player_create();
            session_start = time(NULL); /* Сброс таймера для нового персонажа */
            break;

        case MENU_SHOW_CARD:
            if (require_player(player)) player_print_card(player, player->day, player->hour);
            break;

        case MENU_CLOCK:
            if (require_player(player)) player_show_clock(player->day, player->hour);
            break;

        case MENU_PASS_TIME:
            if (require_player(player)) player_pass_time(player, &player->day, &player->hour);
            break;

        case MENU_REST:
            if (require_player(player)) player_rest(player, &player->day, &player->hour);
            break;

        case MENU_INVENTORY:
            if (require_player(player)) player_print_inventory(player);
            break;

        case MENU_PUT_ITEM:
            if (require_player(player)) player_put_item(player);
            break;

        case MENU_DROP_ITEM:
            if (require_player(player)) player_drop_item(player);
            break;

        case MENU_CLEAR_TRASH:
            if (require_player(player)) player_clear_trash(player);
            break;

        case MENU_FIND_ITEM:
            if (require_player(player)) player_find_item(player);
            break;

        case MENU_DIARY:
            if (require_player(player)) player_write_diary(player, player->day, player->hour);
            break;

        case MENU_CRAFT:
            if (require_player(player)) player_check_craft(player, player->day, player->hour);
            break;

        case MENU_ADVENTURE:
            if (require_player(player)) adventure_mode(player, &player->day, &player->hour);
            break;

        case MENU_SAVE:
             if (require_player(player)) {
                 /* Сохраняем время сессии в файл */
                 double current_session_time = difftime(time(NULL), session_start);
                 player->stats.total_play_time += current_session_time;
               
                 save_player(player, SAVE_FILE);
               
                 /* Откатываем назад, чтобы не засчитать дважды, и сбрасываем таймер */
                 player->stats.total_play_time -= current_session_time;
                 session_start = time(NULL);
             }
             break;
             
        case MENU_LOAD:
            if (!player) player = player_create();
            if (load_player(player, SAVE_FILE)) {
                /* успешно */
                session_start = time(NULL); /* Сбрасываем таймер после загрузки */
            }
            else {
                player_destroy(&player);
            }
            break;

        case MENU_STATS:
            /* Передаем session_start в функцию, чтобы она посчитала актуальное время */
            if (require_player(player)) print_stats(player, session_start);
            break;

        default:
            printf("Нет такого пункта меню.\n");
            break;
        }
    }

    /* При выходе сохраняем накопленное время в структуру */
    if (player) {
        double current_session_time = difftime(time(NULL), session_start);
        player->stats.total_play_time += current_session_time;

        print_stats(player, 0); /* Таймер уже учтен, передаем 0 */
        player_destroy(&player);
    }
    return 0;
}
