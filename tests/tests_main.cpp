#include <gtest/gtest.h>
#include <memory>
#include <odb/connection.hxx>
#include <odb/transaction.hxx>
#if defined(ODB_DATABASE_TYPE_PGSQL)
#  include <odb/pgsql/database.hxx>
#elif defined(ODB_DATABASE_TYPE_SQLITE)
#  include <odb/sqlite/database.hxx>
#else
#  error "КРИТИЧЕСКАЯ ОШИБКА: CMake не передал ни ODB_DATABASE_TYPE_PGSQL, ни ODB_DATABASE_TYPE_SQLITE!"
#endif

#include "Database.hpp"
#include "User.hpp"


class DatabaseTest : public ::testing::Test {
    void SetUp() override {
        Database::dropAllTable();
    }
};

// 1. Тест успешного создания объекта 
TEST_F(DatabaseTest, CreateDatabase) {
    // Создаем указатель на тип
    User user("Дмитрий", "dima@mail.com");

    // Сохраняем указатель на тип в базе данных, проверяем возвращаемый результат
    EXPECT_TRUE(user.save()); 
}

// 2. Тест успешной загрузки объекта
TEST_F(DatabaseTest, loadDataBase) {
    // Создаём данные сами — не зависим от других тестов
    User user("Дмитрий", "dima@mail.com");
    ASSERT_TRUE(user.save());

    auto users = Database::getAll<User>();
    ASSERT_EQ(users.size(), 1);
    EXPECT_EQ(users[0]->email, "dima@mail.com");
    EXPECT_EQ(users[0]->name, "Дмитрий");
}

// 3. Тест успешного изменения объекта
TEST_F(DatabaseTest, UpdateDataBase) {
    User user("Дмитрий", "dima@mail.com");
    ASSERT_TRUE(user.save());

    auto loaded = Database::get<User>(user.id);
    ASSERT_NE(loaded, nullptr);

    loaded->email = "dima123@mail.com";
    ASSERT_TRUE(loaded->update());

    auto reloaded = Database::get<User>(user.id);
    ASSERT_NE(reloaded, nullptr);
    EXPECT_EQ(reloaded->email, "dima123@mail.com");
}

// 4. Тест попытки загрузки несуществующего объекта
TEST_F(DatabaseTest, LoadNotExistDatabase) {
    std::shared_ptr<User> user = Database::get<User>(99999); 

    EXPECT_EQ(user, nullptr);
}

// 5. Тест актуализации измененного объекта
TEST_F(DatabaseTest, ActualDataBase) {
    // Готовим состояние: объект с email = dima123@mail.com в БД
    User user("Дмитрий", "dima@mail.com");
    ASSERT_TRUE(user.save());
    user.email = "dima123@mail.com";
    ASSERT_TRUE(user.update());

    // Загружаем объект и меняем его локально (без update)
    auto loaded = Database::get<User>(user.id);
    ASSERT_NE(loaded, nullptr);
    loaded->email = "dima321@mail.com";
    EXPECT_EQ(loaded->email, "dima321@mail.com");

    // actual() должен откатить изменения к тому, что в БД
    ASSERT_TRUE(loaded->actual());
    EXPECT_EQ(loaded->email, "dima123@mail.com");
}

// 6. Тест удаления записи
TEST_F(DatabaseTest, RemoveDataBase) {
    User dmitry("Дмитрий", "dima@mail.com");
    User yuri("Юрий", "yuriy@mail.com");
    ASSERT_TRUE(dmitry.save());
    ASSERT_TRUE(yuri.save());
    ASSERT_EQ(Database::getAll<User>().size(), 2);

    for (auto& u : Database::getAll<User>()) {
        if (u->name == "Дмитрий") {
            u->remove();
        }
    }

    auto remaining = Database::getAll<User>();
    ASSERT_EQ(remaining.size(), 1);
    EXPECT_EQ(remaining[0]->name, "Юрий");
}

/// 7. Тест поиска данных в таблице
TEST_F(DatabaseTest, FindInDatabase) {
    // Подготовка тестовых данных: добавляем двух пользователей с одинаковым именем
    auto user1 = std::make_shared<User>();
    user1->name = "Alice";
    user1->age = 25;
    user1->save();

    auto user2 = std::make_shared<User>();
    user2->name = "Alice";
    user2->age =30;
    user2->save();

    auto user3 = std::make_shared<User>();
    user3->name = "Bob";
    user3->age = 40;
    user3->save();

    // --- Сценарий 1: Поиск по полю, где есть несколько совпадений ---
    {
        auto result = Database::find<User>("name", std::string("Alice"));
        
        ASSERT_TRUE(result.has_value());             // Проверяем, что вернулся не nullopt
        EXPECT_EQ(result->size(), 2);                // Должно найтись ровно 2 записи
        
        // Проверяем, что данные внутри вектора корректны
        EXPECT_EQ((*result)[0].name, "Alice");
        EXPECT_EQ((*result)[1].name, "Alice");
    }

    // --- Сценарий 2: Поиск по уникальному значению (одно совпадение) ---
    {
        auto result = Database::find<User>("age", 40);
        
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->size(), 1);                // Должна найтись 1 запись
        EXPECT_EQ((*result)[0].name, "Bob");
    }

    // --- Сценарий 3: Поиск несуществующих данных ---
    {
        auto result = Database::find<User>("name", std::string("Charlie"));
        
        EXPECT_FALSE(result.has_value());            // Должен вернуться std::nullopt
    }

    Database::clear<User>();
}

// 8. Тест очистки всех данных таблицы
TEST_F(DatabaseTest, ClearTableDataBase) {
    User user = User("Дмитрий", "dima@mail.com");

    // Сохраняем еще одну запись
    EXPECT_TRUE(user.save()); 

    User user1 = User("Петр", "Petr@mail.com");

    // Сохраняем еще одну запись
    EXPECT_TRUE(user1.save()); 

    User user2 = User("Петр", "Petr@mail.com");

    // Сохраняем еще одну запись
    EXPECT_TRUE(user2.save()); 

    // Проверяем, что записей теперь две
    EXPECT_EQ(Database::getAll<User>().size(), 3);

    // Очищаем таблицу
    EXPECT_TRUE(Database::clear<User>());

    // Проверяем что не осталось не одной записи в таблице
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 9. Тест успешного добавления объекта через add()
TEST_F(DatabaseTest, AddDatabase) {
    User user("Дмитрий", "dima@mail.com");

    // Изначально id не задан
    EXPECT_EQ(user.id, 0u);

    // Добавляем объект в БД
    EXPECT_TRUE(Database::add(user));

    // После persist ODB должен присвоить id
    EXPECT_NE(user.id, 0u);

    // Проверяем, что запись реально попала в БД
    auto users = Database::getAll<User>();
    ASSERT_EQ(users.size(), 1);
    EXPECT_EQ(users[0]->name, "Дмитрий");
    EXPECT_EQ(users[0]->email, "dima@mail.com");
}

// 10. Тест защиты от повторного добавления уже сохранённого объекта
TEST_F(DatabaseTest, AddAlreadyPersistedDatabase) {
    User user("Дмитрий", "dima@mail.com");

    // Первое добавление — успешно
    EXPECT_TRUE(Database::add(user));
    EXPECT_NE(user.id, 0u);

    // Повторное добавление того же объекта должно быть отклонено
    EXPECT_FALSE(Database::add(user));

    // В БД должна остаться ровно одна запись
    EXPECT_EQ(Database::getAll<User>().size(), 1);
}

// 11. Тест добавления нескольких объектов разных типов данных
TEST_F(DatabaseTest, AddMultipleObjectsDatabase) {
    User user1("Дмитрий", "dima@mail.com");
    User user2("Петр",   "petr@mail.com");
    User user3("Юрий",   "yuriy@mail.com");

    EXPECT_TRUE(Database::add(user1));
    EXPECT_TRUE(Database::add(user2));
    EXPECT_TRUE(Database::add(user3));

    // Все три объекта должны иметь уникальные ненулевые id
    EXPECT_NE(user1.id, 0u);
    EXPECT_NE(user2.id, 0u);
    EXPECT_NE(user3.id, 0u);
    EXPECT_NE(user1.id, user2.id);
    EXPECT_NE(user2.id, user3.id);
    EXPECT_NE(user1.id, user3.id);

    // Проверяем, что в БД три записи
    EXPECT_EQ(Database::getAll<User>().size(), 3);

    // Проверяем, что можно загрузить каждый объект по его id
    auto loaded1 = Database::get<User>(user1.id);
    ASSERT_NE(loaded1, nullptr);
    EXPECT_EQ(loaded1->email, "dima@mail.com");

    auto loaded2 = Database::get<User>(user2.id);
    ASSERT_NE(loaded2, nullptr);
    EXPECT_EQ(loaded2->email, "petr@mail.com");
}

// 12. Тест addAndGetId — возвращает корректный id добавленного объекта
TEST_F(DatabaseTest, AddAndGetIdDatabase) {
    User user("Дмитрий", "dima@mail.com");

    unsigned long id = Database::addAndGetId(user);

    // id должен быть ненулевым и совпадать с id самого объекта
    EXPECT_NE(id, 0u);
    EXPECT_EQ(id, user.id);

    // По этому id объект должен загружаться из БД
    auto loaded = Database::get<User>(id);
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(loaded->name, "Дмитрий");
    EXPECT_EQ(loaded->email, "dima@mail.com");
}

// 13. Тест addAndGetId при ошибке (объект уже сохранён) — должен вернуть 0
TEST_F(DatabaseTest, AddAndGetIdAlreadyPersistedDatabase) {
    User user("Дмитрий", "dima@mail.com");

    // Первое добавление — успешно
    unsigned long id1 = Database::addAndGetId(user);
    EXPECT_NE(id1, 0u);

    // Повторное добавление того же объекта — должно вернуть 0
    unsigned long id2 = Database::addAndGetId(user);
    EXPECT_EQ(id2, 0u);

    // В БД должна остаться ровно одна запись
    EXPECT_EQ(Database::getAll<User>().size(), 1);
}

// 14. Тест использования add в связке с find()
TEST_F(DatabaseTest, AddAndFindDatabase) {
    User user1("Alice", "alice@mail.com");
    user1.age = 25;
    User user2("Alice", "alice2@mail.com");
    user2.age = 30;
    User user3("Bob",   "bob@mail.com");
    user3.age = 40;

    EXPECT_TRUE(Database::add(user1));
    EXPECT_TRUE(Database::add(user2));
    EXPECT_TRUE(Database::add(user3));

    auto result = Database::find<User>("name", std::string("Alice"));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 2);

    // Проверяем, что добавленные объекты доступны через find по уникальному полю
    auto bobResult = Database::find<User>("age", 40);
    ASSERT_TRUE(bobResult.has_value());
    EXPECT_EQ(bobResult->size(), 1);
    EXPECT_EQ((*bobResult)[0].name, "Bob");
}

// 15. Тест add в связке с remove — добавленный объект можно удалить
TEST_F(DatabaseTest, AddThenRemoveDatabase) {
    User user("Дмитрий", "dima@mail.com");

    EXPECT_TRUE(Database::add(user));
    EXPECT_EQ(Database::getAll<User>().size(), 1);

    // Удаляем по id через статический метод
    EXPECT_TRUE(Database::remove<User>(user.id));
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 16. Тест экземплярного remove() — успешное удаление сохранённого объекта
TEST_F(DatabaseTest, InstanceRemovePersistedDatabase) {
    User user("Дмитрий", "dima@mail.com");
    EXPECT_TRUE(user.save());
    ASSERT_NE(user.id, 0u);

    // В БД одна запись
    ASSERT_EQ(Database::getAll<User>().size(), 1);

    // Удаляем через экземплярный метод
    EXPECT_TRUE(user.remove());

    // В БД пусто
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 17. Тест экземплярного remove() на несохранённом объекте — должен вернуть false
TEST_F(DatabaseTest, InstanceRemoveNotPersistedDatabase) {
    // Объект создан, но НЕ сохранён — id == 0
    User user("Дмитрий", "dima@mail.com");
    ASSERT_EQ(user.id, 0u);

    // Удаление несохранённого объекта должно провалиться
    EXPECT_FALSE(user.remove());

    // В БД по-прежнему пусто
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 18. Тест экземплярного remove() — не затрагивает другие записи
TEST_F(DatabaseTest, InstanceRemoveOnlyTargetDatabase) {
    User user1("Дмитрий", "dima@mail.com");
    User user2("Петр",   "petr@mail.com");
    User user3("Юрий",   "yuriy@mail.com");

    ASSERT_TRUE(user1.save());
    ASSERT_TRUE(user2.save());
    ASSERT_TRUE(user3.save());
    ASSERT_EQ(Database::getAll<User>().size(), 3);

    // Удаляем только среднего
    EXPECT_TRUE(user2.remove());

    // Осталось двое
    auto users = Database::getAll<User>();
    ASSERT_EQ(users.size(), 2);

    // Проверяем, что остались именно Дмитрий и Юрий
    bool hasDmitry = false;
    bool hasYuri   = false;
    bool hasPetr   = false;
    for (const auto& u : users) {
        if (u->name == "Дмитрий") hasDmitry = true;
        if (u->name == "Юрий")    hasYuri   = true;
        if (u->name == "Петр")    hasPetr   = true;
    }
    EXPECT_TRUE(hasDmitry);
    EXPECT_TRUE(hasYuri);
    EXPECT_FALSE(hasPetr);
}

// 19. Тест экземплярного remove() — повторное удаление того же объекта
TEST_F(DatabaseTest, InstanceRemoveTwiceDatabase) {
    User user("Дмитрий", "dima@mail.com");
    ASSERT_TRUE(user.save());

    // Первое удаление — успешно
    EXPECT_TRUE(user.remove());
    EXPECT_EQ(Database::getAll<User>().size(), 0);

    // Второе удаление того же объекта — id всё ещё задан,
    // но записи в БД уже нет → ODB бросит object_not_persistent
    EXPECT_FALSE(user.remove());

    // В БД по-прежнему пусто
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 20. Тест экземплярного remove() на объекте, загруженном из БД через get()
TEST_F(DatabaseTest, InstanceRemoveLoadedDatabase) {
    User original("Дмитрий", "dima@mail.com");
    ASSERT_TRUE(original.save());
    const unsigned long savedId = original.id;

    // Загружаем объект из БД (это уже другой экземпляр User)
    auto loaded = Database::get<User>(savedId);
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(loaded->email, "dima@mail.com");

    // Удаляем загруженный экземпляр
    EXPECT_TRUE(loaded->remove());

    // По этому id объект больше не находится
    EXPECT_EQ(Database::get<User>(savedId), nullptr);
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}

// 21. Тест экземплярного remove() в связке с add() — разные точки входа
TEST_F(DatabaseTest, InstanceRemoveAfterStaticAddDatabase) {
    User user("Дмитрий", "dima@mail.com");

    // Добавляем через статический add()
    ASSERT_TRUE(Database::add(user));
    ASSERT_NE(user.id, 0u);
    EXPECT_EQ(Database::getAll<User>().size(), 1);

    // Удаляем через экземплярный remove() того же объекта
    EXPECT_TRUE(user.remove());
    EXPECT_EQ(Database::getAll<User>().size(), 0);
}