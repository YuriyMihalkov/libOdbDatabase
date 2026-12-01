# C++ OdbDatabase (PostgreSQL/Sqlite)

Легковесная объектно-ориентированная обертка над ORM-библиотекой **ODB** для C++. Проект предоставляет удобный шаблонный CRUD-интерфейс для работы с сущностями и ориентирован на работу с СУБД **PostgreSQL**, при необходимости могут быть легко поддержаны остальные платформы, поддерживаемые библиотекой **ODB**.

## Цель создания

Максимально упростить работу с реляционной базой данных, без необходимости написания больших объемов кода.

## 🚀 Особенности
* **Полиморфная модель данных**: Базовый класс `Database` размечен прагмой `#pragma db object polymorphic`, что позволяет прозрачно наследовать от него любые таблицы и сущности БД.
* **Шаблонный CRUD**: Универсальные методы `save()`, `actual()`, `update()` и `remove()` для управления записями без написания сырого SQL.
* **Потокобезопасность**: Все критические операции синхронизированы с помощью внутреннего `std::mutex`.
* **Инспекция схем PostgreSQL**: Встроенная поддержка получения списка таблиц напрямую из системного каталога `information_schema.tables` и функции безопасной очистки данных (`Drop`).

## ⚙️ Особенности использования

* Все классы объектов, которые планируется разместить в SQL-базе данных должны находиться в папке **"entities_database"** для автоматического добавления их в компилятор ODB ORM. Данная папка может находиться в любом месте проекта, так же их может быть несколько и все они будут обработаны при сборке проекта. 
* Классы объектов должны наследоваться от класса **"Database"**
* В классах должна быть указана специальная прагма, согласно [мануалу](https://www.codesynthesis.com/products/odb/doc/manual.xhtml#14) ODB ODB. Примеры такого класса имеются примерах использования.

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

Перед сборкой проекта убедитесь, что в вашей системе установлены следующие компоненты:

1. **Компилятор C++** с поддержкой стандарта C++17 или выше (GCC, Clang).
2. **Система сборки CMake** версии 3.15 или выше.
3. **Клиентские библиотеки PostgreSQL**: `libpq-dev` (для Linux) или официальный PostgreSQL SDK.
4. **Компилятор ODB**: утилита командной строки `odb`.
5. **Рантайм-библиотеки ODB для PostgreSQL**: `libodb`, а атк же `libodb-pgsql` или `libodb-sqlite`.

### Установка dependencies (на примере Ubuntu/Debian):
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libpq-dev
sudo apt install postgresql-server-dev-all postgresql sqlite3
sudo apt-get install odb libodb-dev libodb-pgsql-dev libodb-sqlite
```

---

## 💻 Пример использования

### 1. Создание сущности (Entity)
Чтобы отобразить C++ класс в таблицу PostgreSQL, унаследуйте его от `Database`:

```cpp
// tests/entities_database/User.hpp
#pragma once
#include "Database.hpp"
#include <string>

#pragma db object table("users")
class Users : public Database {
public:
    User() = default;
    User(std::string name, std::string email) 
        : name(std::move(name)), email(std::move(email)) {}

    std::string name;

    #pragma db type("VARCHAR(255)") unique
    std::string email;
};
```

### 2. CRUD операции и работа с базой
```cpp
#include "Database.hpp"
#include "entities_database/User.hpp"
#include <iostream>

int main() {
    // 1. Создание и сохранение объекта в PostgreSQL
    Users user = User("Иван", "ivan@example.com");
    if (user.save()) {
        std::cout << "Пользователь сохранен в PG с ID: " << user->id << std::endl;
    }

    // 2. Получение объекта по ID
    unsigned long userId = user->id;
    std::shared_ptr<User> loadedUser = Database::get<User>(userId);
    
    if (loadedUser) {
        std::cout << "Загружен из PG: " << loadedUser->name << std::endl;
    }

    // 3. Обновление данных
    user->name = "Иван Измененный";
    user->update();

    // 4. Удаление объекта
    user->remove<User>();

    // 5. Работа со схемой PostgreSQL
    auto tables = Database::getTablesBySchema("public");
    std::cout << "Список таблиц в схеме public:\n";
    for (const auto& table : tables) {
        std::cout << " - " << table << "\n";
    }

    return 0;
}
```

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

Перед запуском тестов убедитесь, что у вас поднят тестовый инстанс PostgreSQL, а параметры подключения в `DatabaseManager.hpp` или переменные окружения настроены корректно.

```bash
cd build
ctest --output-on-failure
```
---
