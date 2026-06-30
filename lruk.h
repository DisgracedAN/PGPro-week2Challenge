#ifndef LRUK_H
#define LRUK_H
#include <stddef.h>   // size_t
#include <stdbool.h>  // bool

//дескриптор кэша
typedef struct LRUKCache LRUKCache;

//Создаёт кэш lru-k
//capacity-максимальное число элементов, которое хранит кэш
//k-параметер количества последних доступов, которые нужно учитывать
//hash_fn-функция хэширования ключей, результат которой передаётся в виде size_t
//cmp_keys-результат функции сравнения ключей(0, если ключи равны)
//возвращает указатель на созданный кэш, или NULL при ошибке

LRUKCache* lruk_create(int capacity, int k, size_t(*hash_fn)(const void*), int(*cmp_keys)(const void*, const void*));

//обновление или регистрация пары ключ-значение: если существует, то обновляется и регистрируется новый доступ
//если кэш переполнен-вытесняется элемент с наименьшим приоритетом
//cache-указатель на кэш
//key-указатель на ключ(должен быть действительным, пока находится в кэше)
//value-указатель на значение 
//возвращает true/false при успехе/неудаче

bool lruk_put(LRUKCache* cache, const void* key, void* value);

//получает значение из кэша по переданному ключу и регистрирует доступ к нему
//cache-указатель на кэш
//key-ключ
//возвращает значение или NULL, если ключ не найден
void* lruk_get(LRUKCache* cache, const void* key);


//вытесняет ключ из кэша
//cache-кэш
//key-ключ для удаления
//возвращает true,если значение с ключом вытеснено и false, если ключ не найден
bool lruk_remove(LRUKCache* cache, const void* key);


//Удаляет кэш и очищает занимаемую им память
//cache-указатель на кэш для отчистки

void lruk_destroy(LRUKCache* cache);


#endif 

