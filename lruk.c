#include "lruk.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>  // bool

//структуры данных

//ячейка кэша
typedef struct {
	const void* key;//ключ
	void* value;//значение
	unsigned long long* history;//кольцевой буфер хранения последних k доступов
	int hist_capacity;//размер истории доступов k
	int hist_count;//сколько фактически доступов записано(<=hist_capacity)
	int hist_idx;//индекс, куда будет записан следующий временной штамп
	bool occupied;//занята ли ячейка
}CacheEntry;

//основной кэш LRU-K
typedef struct LRUKCache {
	int capacity;//Макс. кол-во элементов
	int k;//параметр k
	CacheEntry* entries;//массив ячеек размером capacity
	//Простейшая хеш‑таблица с открытой адресацией (линейное пробирование)
	//Связывает ключи с индексами в массиве entries
	int* hash_table;//Массив индексов (или -1, если пусто)
	int hash_size;//размер хэш-таблицы(простое число > 2*capacity)

	unsigned long long current_time;//монотонно возрастающее логическое время(счётчик доступов)

	//пользовательские функции
	size_t(*hash_fn)(const void*);//функция хэширования
	int(*cmp_keys)(const void*, const void*);//функция сравнения ключей

};

//поиск следующего простого числа >= n
static int next_prime(int n) {
	if (n <= 2) return 2;
	if (n % 2 == 0) n++;
	for (;;n += 2) {
		int is_prime = 1;
		for (int i = 3;i * i <= n;i += 2) {
			if (n % i == 0) { is_prime = 0;break; }
		}
		if (is_prime) return n;
	}
}

//работа с хэш-таблицей
// Инициализация хеш‑таблицы 
static void ht_init(LRUKCache* cache) {
    cache->hash_size = next_prime(2 * cache->capacity);
    cache->hash_table = (int*)malloc(sizeof(int) * cache->hash_size);
    for (int i = 0; i < cache->hash_size; i++)
        cache->hash_table[i] = -1;   // -1 означает свободную ячейку
}

//Найти индекс записи в массиве entries по ключу. Возвращает -1, если нет
static int ht_find(LRUKCache* cache, const void* key) {
    size_t hash = cache->hash_fn(key);
    int idx = hash % cache->hash_size;

    //Линейное пробирование 
    while (cache->hash_table[idx] != -1) {
        int entry_idx = cache->hash_table[idx];
        if (cache->entries[entry_idx].occupied &&
            cache->cmp_keys(cache->entries[entry_idx].key, key) == 0) {
            return entry_idx;
        }
        idx = (idx + 1) % cache->hash_size;
    }
    return -1;
}

//Вставить запись (entry_idx) в хеш‑таблицу. Ключа там быть не должно
static void ht_insert(LRUKCache* cache, const void* key, int entry_idx) {
    size_t hash = cache->hash_fn(key);
    int idx = hash % cache->hash_size;

    while (cache->hash_table[idx] != -1) {
        idx = (idx + 1) % cache->hash_size;
    }
    cache->hash_table[idx] = entry_idx;
}

//Удалить ключ из хеш‑таблицы
static void ht_delete(LRUKCache* cache, const void* key) {
    size_t hash = cache->hash_fn(key);
    int idx = hash % cache->hash_size;

    while (cache->hash_table[idx] != -1) {
        int entry_idx = cache->hash_table[idx];
        if (cache->entries[entry_idx].occupied &&
            cache->cmp_keys(cache->entries[entry_idx].key, key) == 0) {
            cache->hash_table[idx] = -1;
            return;
        }
        idx = (idx + 1) % cache->hash_size;
    }
}

//Приоритет и вытеснение

//Вычисление приоритета записи для LRU-K
//приоритет-временный штамп К-го с конца доступа (самый старый из K последних)
//Если доступов меньше K, приоритет = 0 (наименьший возможный, т.е. высший приоритет к вытеснению)
//Среди записей с приоритетом 0 дополнительно сравниваем время последнего доступа
//Чем меньше время, тем раньше был доступ – таких вытесняем первыми

static unsigned long long compute_priority(const CacheEntry* entry, int K) {
    if (entry->hist_count < K) return 0;//недостаток истории ставит минимальный приоритет
    return entry->history[entry->hist_idx];//В кольцевом буфере hist_idx указывает на ячейку,куда будет записан следующий доступ
                                           //=>именно она хранит самый старый доступ из последних K

}

//Находит индекс записи, которую следует вытеснить
//Линейно сканирует все занятые ячейки и выбирает ту, у которой наименьший приоритет
//При равном приоритете (особенно когда оба 0) сравнивает время последнего доступа
//cache-указатель на кэш
//возвращает индекс записи‑жертвы (гарантированно существует, если кэш полон)

static int find_victim(LRUKCache* cache) {
    int victim = -1;
    unsigned long long min_priority = ULLONG_MAX;
    unsigned long long min_last_time = ULLONG_MAX;

    for (int i = 0;i < cache->capacity;i++) {
        if (!cache->entries[i].occupied) continue;
        unsigned long long prio = compute_priority(&cache->entries[i], cache->k);
        //определяем время последнего доступа, если есть
        unsigned long long last_time = 0;
        if (cache->entries[i].hist_count > 0) {
            int last_idx = (cache->entries[i].hist_idx - 1 + cache->k) % cache->k;
            last_time = cache->entries[i].history[last_idx];
        }
        // Выбираем элемент с наименьшим приоритетом.
        // При равном приоритете (особенно когда оба равны 0) выбираем тот,
        // у которого последний доступ был раньше (меньше last_time).
        if (prio < min_priority ||
            (prio == min_priority && last_time < min_last_time)) {
            victim = i;
            min_priority = prio;
            min_last_time = last_time;
        }
    }
    return victim;
}

//основной API
//создание LRU-K
LRUKCache* lruk_create(int capacity, int k, size_t(*hash_fn)(const void*), int(*cmp_keys)(const void*, const void*)) {
    if (capacity <= 0 || k <= 0) return NULL;
    LRUKCache* cache = (LRUKCache*)malloc(sizeof(LRUKCache));
    if (!cache) return NULL;
    cache->capacity = capacity;
    cache->k = k;
    cache->hash_fn = hash_fn;
    cache->cmp_keys = cmp_keys;
    cache->current_time = 0;

    //память под массив записей
    cache->entries = (CacheEntry*)malloc(sizeof(CacheEntry) * capacity);
    if (!cache->entries) { free(cache);return NULL; }

    //Инициализируем каждую запись: выделяем кольцевой буфер истории, отмечаем как свободную
    for (int i = 0;i < capacity;i++) {
        cache->entries[i].key = NULL;
        cache->entries[i].value = NULL;
        cache->entries[i].history = (unsigned long long*)malloc(sizeof(unsigned long long) * k);
        if (!cache->entries[i].history) {
            //Если не удалось выделить память для истории, освобождаем уже созданное
            for (int j = 0; j < i; j++) free(cache->entries[j].history);
            free(cache->entries);
            free(cache);
            return NULL;
        }
        cache->entries[i].hist_capacity = k;
        cache->entries[i].hist_count = 0;
        cache->entries[i].hist_idx = 0;
        cache->entries[i].occupied = false;
    }
    ht_init(cache);
    return cache;
}
//вставка/обновление
bool lruk_put(LRUKCache* cache, const void* key, void* value) {
    if (!cache) return false;
    //проверка на наличие ключа
    int idx = ht_find(cache, key);
    if (idx != -1) {
        cache->entries[idx].value = value;
        goto record_access;
    }
    //ключ новый-ищем слот
    int free_slot = -1;
    for (int i = 0;i < cache->capacity;i++) {
        if (!cache->entries[i].occupied) { free_slot = i;break; }
    }
   
    if (free_slot == -1) {
        //места нет-ищем жертву
        free_slot = find_victim(cache);
        ht_delete(cache, cache->entries[free_slot].key);
        cache->entries[free_slot].occupied = false;

    }
    //Заполняем слот 
    cache->entries[free_slot].key = key;
    cache->entries[free_slot].value = value;
    //История пока пуста
    cache->entries[free_slot].hist_count = 0;
    cache->entries[free_slot].hist_idx = 0;
    cache->entries[free_slot].occupied = true;

    //Регистрируем в хеш‑таблице 
    ht_insert(cache, key, free_slot);
    idx = free_slot;
record_access:
    //Увеличиваем логическое время и записываем его в историю
    cache->current_time++;
    unsigned long long now = cache->current_time;
    CacheEntry* e = &cache->entries[idx];
    e->history[e->hist_idx] = now;
    e->hist_idx=(e->hist_idx + 1) % e->hist_capacity;
    if (e->hist_count < e->hist_capacity) e->hist_count++;
    return true;
}

//получение значения по ключу
void* lruk_get(LRUKCache* cache, const void* key) {
    if (!cache) return NULL;
    int idx = ht_find(cache, key);
    if (idx == -1)return NULL;
    cache->current_time++;
    unsigned long long now = cache->current_time;
    CacheEntry* e = &cache->entries[idx];
    e->history[e->hist_idx] = now;
    e->hist_idx = (e->hist_idx + 1) % e->hist_capacity;
    if (e->hist_count < e->hist_capacity) e->hist_count++;
    return e->value;
}
//вытесняет ключ из кэша
bool lruk_remove(LRUKCache* cache, const void* key) {
    if (!cache) return false;
    int idx = ht_find(cache, key);
    if (idx == -1)return false;
    ht_delete(cache, key);
    cache->entries[idx].occupied = false;
    return true;

}
//Удаляет кэш и очищает занимаемую им память

void lruk_destroy(LRUKCache* cache) {
    if (!cache) return;
    for (int i = 0; i < cache->capacity; i++)
        free(cache->entries[i].history);
    free(cache->entries);
    free(cache->hash_table);
    free(cache);
}



