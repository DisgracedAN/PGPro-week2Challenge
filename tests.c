#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "lruk.h"

//Вспомогательные функции для тестов с целочисленными ключами 
size_t int_hash(const void* key) {
    return (size_t)(*(const int*)key);
}
int int_cmp(const void* a, const void* b) {
    return *(const int*)a - *(const int*)b;
}

//Автоматические тесты
void run_automatic_tests(void) {
    printf("Автоматические тесты LRU‑K\n");

    //Тест 1: создание с некорректными параметрами 
    assert(lruk_create(0, 2, int_hash, int_cmp) == NULL);
    assert(lruk_create(5, 0, int_hash, int_cmp) == NULL);
    printf("  [OK] Создание с некорректными параметрами\n");

    //Тест 2: базовые операции put/get/remove
    LRUKCache* c = lruk_create(3, 2, int_hash, int_cmp);
    assert(c != NULL);

    int k1 = 10, k2 = 20, k3 = 30, k4 = 40;
    int v1 = 100, v2 = 200, v3 = 300, v4 = 400;

    assert(lruk_put(c, &k1, &v1));   // t=1
    assert(lruk_put(c, &k2, &v2));   // t=2
    assert(lruk_put(c, &k3, &v3));   // t=3

    assert(lruk_get(c, &k1) == &v1); // t=4, ключ1 имеет 2 доступа
    assert(lruk_get(c, &k2) == &v2); // t=5
    assert(lruk_get(c, &k3) == &v3); // t=6
    assert(lruk_get(c, &k4) == NULL);// ключ отсутствует

    //Обновление значения
    int v1_new = 999;
    assert(lruk_put(c, &k1, &v1_new)); // t=7, ключ1 обновлён, 3-й доступ
    assert(lruk_get(c, &k1) == &v1_new);

    //Удаление ключа 
    assert(lruk_remove(c, &k2));     // ключ2 удалён
    assert(lruk_get(c, &k2) == NULL);
    assert(lruk_remove(c, &k2) == false); // повторное удаление

    lruk_destroy(c);
    printf("  [OK] Базовые операции put/get/update/remove\n");

    //Тест 3: точное вытеснение при K=2 (LRU‑2) 
    c = lruk_create(3, 2, int_hash, int_cmp);
    //Заполним кэш:
    lruk_put(c, &k1, &v1);   // t=1, k1 доступ 1
    lruk_put(c, &k2, &v2);   // t=2, k2 доступ 1
    lruk_put(c, &k3, &v3);   // t=3, k3 доступ 1
    //Теперь все элементы имеют по 1 доступу (hist_count < K) => приоритет 0
    //При вставке нового элемента должен вытесниться тот, у которого последний доступ раньше,
    //т.е. k1 (t=1)
    lruk_put(c, &k4, &v4);   // t=4, должно вытеснить k1
    assert(lruk_get(c, &k1) == NULL);
    assert(lruk_get(c, &k2) != NULL);
    assert(lruk_get(c, &k3) != NULL);
    assert(lruk_get(c, &k4) != NULL);
    lruk_destroy(c);
    printf("  [OK] Вытеснение при недостатке истории (K=2)\n");

    //Тест 4: вытеснение с использованием K‑го доступа
    c = lruk_create(3, 2, int_hash, int_cmp);
    lruk_put(c, &k1, &v1);   // t=1
    lruk_put(c, &k2, &v2);   // t=2
    lruk_put(c, &k3, &v3);   // t=3
    // k1 получает второй доступ
    lruk_get(c, &k1);        // t=4, k1: два доступа, приоритет = t=1
    // k2 получает два дополнительных доступа
    lruk_get(c, &k2);        // t=5
    lruk_get(c, &k2);        // t=6, k2: два доступа, приоритет = t=5
    // k3 имеет только один доступ – приоритет 0

    // Вставляем k4 – должен вытесниться k3 (приоритет 0)
    lruk_put(c, &k4, &v4);   // t=7
    assert(lruk_get(c, &k1) != NULL);
    assert(lruk_get(c, &k2) != NULL);
    assert(lruk_get(c, &k3) == NULL);
    assert(lruk_get(c, &k4) != NULL);

    int k5 = 50, v5 = 500;
    lruk_put(c, &k5, &v5);   // t=8

    assert(lruk_get(c, &k1) == NULL);   
    assert(lruk_get(c, &k4) != NULL);   
    assert(lruk_get(c, &k5) != NULL);
    lruk_destroy(c);
    printf("  [OK] Точное вытеснение по K‑му доступу (K=2)\n");

    //Тест 5: K=3 (аналог LRU‑3) 
    c = lruk_create(2, 3, int_hash, int_cmp);
    int a = 1, b = 2;
    lruk_put(c, &a, &v1);   // t=1
    lruk_put(c, &b, &v2);   // t=2
    //Оба имеют по 1 доступу – приоритет 0. Теперь дадим a ещё 2 доступа
    lruk_get(c, &a);        // t=3
    lruk_get(c, &a);        // t=4 – теперь у a три доступа, приоритет = t=1
    //b всё ещё с одним доступом (приоритет 0). Вставляем новый ключ – должен вытесниться b
    int ckey = 3, cval = 300;
    lruk_put(c, &ckey, &cval); // t=5
    assert(lruk_get(c, &b) == NULL);
    assert(lruk_get(c, &a) != NULL);
    assert(lruk_get(c, &ckey) != NULL);
    lruk_destroy(c);
    printf("  [OK] Работа с K=3\n");

    printf("Все автоматические тесты пройдены.\n\n");
}

//Демонстрационные сценарии 
void run_demo(void) {
    printf("Демонстрация LRU‑K кэша\n\n");

    //Пример 1: отличие LRU‑1 от LRU‑2 на классическом паттерне 
    printf("Сравнение LRU‑1 (K=1) и LRU‑2 (K=2) \n");
    printf("Шаблон доступа: A,B,C,A,B (емкость кэша = 2)\n");

    //LRU‑1 (K=1) – стандартный LRU 
    LRUKCache* lru1 = lruk_create(2, 1, int_hash, int_cmp);
    int A = 1, B = 2, C = 3;
    int va = 1, vb = 2, vc = 3;

    lruk_put(lru1, &A, &va);  // кэш: [A]
    lruk_put(lru1, &B, &vb);  // кэш: [A, B]
    lruk_put(lru1, &C, &vc);  // вытесняет A (самый старый доступ), кэш: [B, C]
    lruk_get(lru1, &A);       // промах
    printf("LRU‑1: после A,B,C, доступ к A – %s\n",
        lruk_get(lru1, &A) ? "попадание" : "промах"); // промах

    //LRU‑2 (K=2)
    LRUKCache* lru2 = lruk_create(2, 2, int_hash, int_cmp);
    lruk_put(lru2, &A, &va);  // t=1
    lruk_put(lru2, &B, &vb);  // t=2
    lruk_put(lru2, &C, &vc);  // t=3: у A и B по одному доступу (приоритет 0), у A последний доступ раньше (t=1) -> вытесняется A, кэш: [B, C]
    lruk_get(lru2, &A);       // промах (A уже нет)
    lruk_destroy(lru1);
    lruk_destroy(lru2);

    //Пример с предварительным нагревом ключа A
    printf("\nПовтор с предварительным вторым доступом к A:\n");
    lru2 = lruk_create(2, 2, int_hash, int_cmp);
    lruk_put(lru2, &A, &va);  // t=1
    lruk_put(lru2, &B, &vb);  // t=2
    lruk_get(lru2, &A);       // t=3, теперь у A два доступа, приоритет = t=1
    lruk_put(lru2, &C, &vc);  // t=4: у B один доступ (приоритет 0), у A приоритет 1 -> вытесняется B
    printf("После A,B, доступ к A, затем C:\n");
    printf("A в кэше: %s\n", lruk_get(lru2, &A) ? "да" : "нет");
    printf("B в кэше: %s\n", lruk_get(lru2, &B) ? "да" : "нет");
    printf("C в кэше: %s\n", lruk_get(lru2, &C) ? "да" : "нет");
    lruk_destroy(lru2);

    printf("\nПример с веб‑кешированием (K=2)\n");
    //Имитация запросов к веб‑страницам 
    LRUKCache* web_cache = lruk_create(3, 2, int_hash, int_cmp);
    int p1 = 100, p2 = 200, p3 = 300, p4 = 400;
    int d1 = 111, d2 = 222, d3 = 333, d4 = 444;

    //Пользователь заходит на страницы
    lruk_put(web_cache, &p1, &d1);  // запрос p1
    lruk_put(web_cache, &p2, &d2);  // запрос p2
    lruk_put(web_cache, &p3, &d3);  // запрос p3
    //Популярная страница p1 запрошена снова
    lruk_get(web_cache, &p1);       // второй доступ к p1
    //Теперь приоритеты: p1 имеет 2 доступа (старый t=1), p2 и p3 по одному (приоритет 0)
    //Приходит запрос p4 – должен вытесниться p2 или p3 (оба приоритет 0, выберется более старый последний доступ)
    lruk_put(web_cache, &p4, &d4);  // вытеснится p2 (t=2 < t=3)
    printf("Страница p2 в кэше: %s\n", lruk_get(web_cache, &p2) ? "да" : "нет"); // нет
    printf("Страница p1 в кэше: %s\n", lruk_get(web_cache, &p1) ? "да" : "нет"); // да
    printf("Страница p4 в кэше: %s\n", lruk_get(web_cache, &p4) ? "да" : "нет"); // да
    lruk_destroy(web_cache);

    printf("\nДемонстрация завершена.\n");
}