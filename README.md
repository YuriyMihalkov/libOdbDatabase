# C++ OdbDatabase (PostgreSQL / SQLite)

Легковесная объектно-ориентированная обёртка над ORM-библиотекой **ODB** для C++. Проект предоставляет удобный шаблонный CRUD-интерфейс для работы с сущностями и поддерживает **PostgreSQL** и **SQLite** (выбор — на этапе конфигурации CMake).

## Цель создания

Максимально упростить работу с реляционной базой данных — без написания больших объёмов кода и без привязки к конкретной СУБД.

## 🚀 Особенности

- **Полиморфная модель данных**: базовый класс `Database` размечен прагмой `#pragma db object polymorphic`, что позволяет прозрачно наследовать от него любые сущности БД.
- **Шаблонный CRUD**:
  - экземплярные методы — `save()`, `actual()`, `update()`, `remove()`;
  - статические методы — `add(obj)`, `addAndGetId(obj)`, `get<T>(id)`, `getAll<T>()`, `remove<T>(id)`, `clear<T>()`;
  - поиск по произвольному полю — `find<T>(fieldName, value)`.
- **Потокобезопасность**: все критические операции синхронизированы внутренним `std::mutex`.
- **Кроссплатформенность**: выбор СУБД задаётся при конфигурации (`-DODB_DATABASE_TYPE=sqlite` или `pgsql`). Один и тот же код работает с обеими.
- **Инспекция схем** (`getTablesBySchema`, `dropTable`, `dropAllTable`) — автоматически разводится по диалектам SQLite/PostgreSQL.

## ⚙️ Особенности использования

- Все классы-сущности должны лежать в папке **`entities_database`** — CMake автоматически передаёт их ODB-компилятору. Папок может быть несколько, все будут обработаны.
- Классы-сущности должны наследоваться от **`Database`**.
- В классах должна быть указана прагма `#pragma db object` (см. [мануал ODB](https://www.codesynthesis.com/products/odb/doc/manual.xhtml#14)).

---

## 📁 Структура проекта

```text
├── cmake/
│   ├── FindODB.cmake          # Скрипт поиска установленной библиотеки ODB
│   └── Function.cmake         # Скрипт автоматизации вызова компилятора odb
├── CMakeLists.txt              # Главный конфигурационный файл сборки
├── include/
│   └── Database.hpp            # Интерфейс базового класса БД и представлений
├── src/
│   ├── Database.cpp            # Реализация статических методов и метаданных PostgreSQL
│   ├── DatabaseImpl.tpp        # Реализация шаблонных CRUD-методов (Template Impl)
│   └── DatabaseManager.hpp     # Управление пулом соединений libodb-pgsql
└── tests/
    ├── CMakeLists.txt
    ├── entities_database/
    │   └── User.hpp            # Пример сущности-наследника класса Database
    └── tests_main.cpp          # Модульные тесты
```

---

## 🛠️ Требования к окружению

1. **Компилятор C++** с поддержкой C++20 (GCC 10+, Clang 11+, MSVC 2019+).
2. **CMake** ≥ 3.15.
3. **Клиентская библиотека выбранной СУБД**:
   - PostgreSQL — `libpq-dev`;
   - SQLite — `libsqlite3-dev`.
4. **ODB-компилятор** — утилита `odb` в `PATH`.
5. **Runtime-библиотеки ODB**: `libodb` + `libodb-pgsql` **или** `libodb-sqlite`.

### Установка (Ubuntu / Debian)

```bash
sudo apt-get update
sudo apt-get install build-essential cmake libpq-dev
sudo apt install postgresql-server-dev-all postgresql sqlite3
sudo apt-get install odb libodb-dev libodb-pgsql-dev libodb-sqlite-dev
```

---

## 💻 Пример использования

### 1. Создание сущности

```cpp
// tests/entities_database/User.hpp
#pragma once
#include "Database.hpp"
#include <string>

#pragma db object table("users")
class User : public Database {
public:
    User() = default;
    User(std::string name, std::string email)
        : name(std::move(name)), email(std::move(email)) {}

    std::string name;

    #pragma db type("VARCHAR(255)") unique
    std::string email;

    int age = 0;
};
```

### 2. CRUD-операции

```cpp
#include "Database.hpp"
#include "entities_database/User.hpp"
#include <iostream>

int main() {
    // 1. Добавление нового объекта (статический метод)
    User user("Иван", "ivan@example.com");
    unsigned long userId = Database::addAndGetId(user);
    if (userId != 0) {
        std::cout << "Пользователь добавлен с ID: " << userId << std::endl;
    }

    // 2. Получение объекта по ID
    auto loaded = Database::get<User>(userId);
    if (loaded) {
        std::cout << "Загружен: " << loaded->name << std::endl;
    }

    // 3. Обновление (экземплярный метод)
    user.email = "ivan.new@example.com";
    user.update();

    // 4. Актуализация (перечитать поля из БД)
    loaded->actual();

    // 5. Поиск по произвольному полю
    auto found = Database::find<User>("name", std::string("Иван"));
    if (found) {
        std::cout << "Найдено: " << found->size() << std::endl;
    }

    // 6. Удаление — два эквивалентных способа
    Database::remove<User>(user.id);   // статический, по id
    // или:
    // loaded->remove();                // экземплярный

    // 7. Полная очистка таблицы (данные, схема остаётся)
    Database::clear<User>();

    // 8. Инспекция схем
    auto tables = Database::getTablesBySchema("public");
    for (const auto& t : tables) {
        std::cout << " - " << t << "\n";
    }

    // 9. Сброс схемы к пустому состоянию (удалить + пересоздать)
    Database::dropAllTable();

    return 0;
}
```

### Важно про экземплярные vs статические методы

| Метод | Что делает | Когда использовать |
|---|---|---|
| `obj.save()` | `persist(this)` — сохранить **текущий** объект | Только что созданный объект |
| `Database::add(obj)` | `persist(obj)` — сохранить **переданный** объект | Тот же сценарий, но без вызова через `this` |
| `Database::addAndGetId(obj)` | То же + вернуть `id` | Нужен идентификатор для дальнейших связей |
| `obj.update()` | `update(this)` | Обновить поля существующей записи |
| `obj.actual()` | Перечитать поля из БД | Сбросить локальные изменения |
| `obj.remove()` | `erase(this)` | Удалить загруженный/сохранённый объект |
| `Database::remove<T>(id)` | `load(id)` + `erase()` | Удалить по идентификатору без предварительной загрузки |
| `Database::clear<T>()` | `erase_query<T>()` | Очистить все строки таблицы (схема цела) |

---

## 🔨 Сборка и запуск

1. Создание роли для базы данных

Для использования сервера вам понадобится пользователь с правами на создание базы данных:

<ul>
<li>
<details>
<summary>🐧 <b>Linux</b></summary>

```shell
sudo -u postgres createuser -d \$USER
```

</details>
</li>
<li>
<details>
<summary>🪟 <b>Windows</b></summary>

```cmd
createuser -U postgres -d %USERNAME%
```

</details>
</li>
</ul>

2. Создание базы данных, с которой будет работать сервер

По умолчанию используется имя `my_database`, но вы можете дать любое имя и указать его при запуске сервера:

```shell
createdb my_database
```

3. Проект собирается стандартным для CMake способом. На этапе генерации скрипт `cmake/Function.cmake` автоматически вызывает компилятор `odb` с флагом `--database pgsql` для генерации файлов связи (`.hxx`, `.cxx`, `.ixx`).

<ul>
<li>
<details>
<summary>🐧 <b>Linux</b></summary>

```shell
# 1. Клонируйте репозиторий
git clone git@github.com:YuriyMihalkov/libOdbDatabase.git
cd libOdbDatabase

# 2. Создайте директорию для сборки
mkdir build && cd build

# 3. Сконфигурируйте проект
cmake -DCMAKE_BUILD_TYPE=Release -DODB_DATABASE_TYPE="sqlite" ..

# 4. Скомпилируйте проект и тесты
cmake --build .
```

</details>
</li>
<li>
<details>
<summary>🪟 <b>Windows</b></summary>

```cmd
# 1. Перейдите в папку сборки
cd build

# 2. Сконфигурируйте проект с указанием путей поиска для CMake (разделитель путей внутри переменной — точка с запятой, взятая в кавычки)
cmake -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER="C:/dev/Qt/6.12/Tools/mingw1310_64/bin/g++.exe" -DCMAKE_PREFIX_PATH="C:/dev/libodb;C:/dev/sqlite;C:/dev/gtest;C:/dev/build2" -DCMAKE_BUILD_TYPE=Release -DODB_DATABASE_TYPE="sqlite" -DODB_INCLUDE_PATH="C:/dev/libodb/include"  -DODB_LIBRARY_PATH="C:/dev/libodb/lib" -DODB_BIN_PATH="C:/dev/build2/bin" -DCMAKE_CXX_FLAGS="-IC:/dev/sqlite/include" ..

# 5. Скомпилируйте проект
cmake --build .
```

**Пример:**
```cmd
cd build
cmake -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER="C:/dev/Qt/6.12/Tools/mingw1310_64/bin/g++.exe" -DCMAKE_PREFIX_PATH="C:/dev/libodb;C:/dev/sqlite;C:/dev/gtest;C:/dev/build2" -DCMAKE_BUILD_TYPE=Release -DODB_DATABASE_TYPE="sqlite" -DODB_INCLUDE_PATH="C:/dev/libodb/include"  -DODB_LIBRARY_PATH="C:/dev/libodb/lib" -DODB_BIN_PATH="C:/dev/build2/bin" -DCMAKE_CXX_FLAGS="-IC:/dev/sqlite/include" ..
cmake --build .
```
</details>
</li>
</ul>

---

## 🧪 Запуск тестов

```bash
cd build
ctest --output-on-failure
```

Ожидается **21/21 passed**. Все тесты self-contained — можно запускать в любом порядке и по одному:

```bash
./tests/tests_main                                        # все 21
./tests/tests_main --gtest_filter='DatabaseTest.Add*'     # только add-тесты
./tests/tests_main --gtest_shuffle --gtest_repeat=5       # проверка независимости
```

Для тестов **PostgreSQL** предварительно поднимите тестовый инстанс и проверьте параметры подключения в `config.h` (или `DatabaseManager.hpp`).

---

## 🔍 Заметки по реализации

- **`dropAllTable()`** реализован через `odb::schema_catalog::drop_schema()` + `create_schema()`. Это **удаляет** все таблицы выбранной схемы и **сразу пересоздаёт** её пустой — БД остаётся работоспособной. Ручной обход таблиц с `DROP TABLE` не используется, так как:
  - на PostgreSQL требуется `CASCADE`;
  - на SQLite `CASCADE` не поддерживается, а порядок удаления зависит от FK;
  - `schema_catalog` сам разбирается с порядком и полиморфными иерархиями.
- **`getTablesBySchema()`** на SQLite игнорирует `schemaName` (в SQLite нет схем) и читает `sqlite_master`, исключая служебные таблицы (`sqlite_%`). На PostgreSQL используется `information_schema.tables`.
- **`remove<T>(id)`** делает `load<T>(id)` + `erase()`, а не `erase_query<T>(id = ...)` — для полиморфных иерархий это надёжнее и возвращает корректный `false` на несуществующий `id`.