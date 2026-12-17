#include "Database.hpp"
#include "DatabaseManager.hpp"
#include <odb/database.hxx>
#include <odb/transaction.hxx>
#include <algorithm>
#include <iostream>

#include "Database-odb.hxx" 

// Определение статического мьютекса
std::mutex Database::dbMutex;

bool Database::save() {
    return save_impl<std::remove_reference_t<decltype(*this)>>();
}

bool Database::actual() {
    return actual_impl<std::remove_reference_t<decltype(*this)>>();
}

bool Database::update() {
    return update_impl<std::remove_reference_t<decltype(*this)>>();
}

bool Database::remove() {
    return remove_impl<std::remove_reference_t<decltype(*this)>>();
}

void Database::dropAllTable() {
    try {
        std::lock_guard<std::mutex> lock(dbMutex);
        odb::database& database = DatabaseManager::instance().getDatabase();
        odb::transaction transaction(database.begin());

        if (odb::schema_catalog::exists(database, "")) {
            odb::schema_catalog::drop_schema(database, "");
        }
        odb::schema_catalog::create_schema(database, "");

        transaction.commit();
    } catch (const std::exception& error) {
        std::cerr << "Ошибка при очистке таблиц: " << error.what() << std::endl;
    }
}

std::vector<std::string> Database::getTablesBySchema(const std::string& schemaName) {
    std::vector<std::string> tables;
    std::lock_guard<std::mutex> lock(dbMutex);
    try {
        odb::database& database = DatabaseManager::instance().getDatabase();
        odb::transaction transaction(database.begin());

#if defined(ODB_DATABASE_TYPE_SQLITE)
        (void)schemaName;
        odb::result<SchemaTableView> result(database.query<SchemaTableView>());
        for (const SchemaTableView& row : result) {
            tables.push_back(row.table_name);
        }
#else
        std::string lowerSchema = schemaName;
        std::transform(lowerSchema.begin(), lowerSchema.end(), lowerSchema.begin(), 
                       [](unsigned char c){ return std::tolower(c); });

        std::string sqlWhere = "WHERE table_schema = '" + lowerSchema + "' AND table_type = 'BASE TABLE'";
        odb::result<SchemaTableView> result(database.query<SchemaTableView>(odb::query<SchemaTableView>(sqlWhere)));
        for (const SchemaTableView& row : result) {
            tables.push_back(row.table_name);
        }
#endif
        
        transaction.commit();
    } catch (const odb::exception& error) {
        std::cerr << "Ошибка при получении списка таблиц: " << error.what() << std::endl;
    }
    return tables;   
}

void Database::dropTable(const std::string& tableName) {
    if (tableName.empty()) {
        return;
    }
    std::lock_guard<std::mutex> lock(dbMutex);
    try {
        odb::database& database = DatabaseManager::instance().getDatabase();
        odb::connection_ptr connection = database.connection();
        odb::transaction transaction(connection->begin());

#if defined(ODB_DATABASE_TYPE_SQLITE)
        std::string sql = "DROP TABLE IF EXISTS \"" + tableName + "\";";
#else
        std::string sql = "DROP TABLE IF EXISTS \"" + tableName + "\" CASCADE;";
#endif
        connection->execute(sql);
        transaction.commit();
        std::cout << "[Database] Таблица \"" << tableName << "\" успешно удалена." << std::endl;
    } catch (const odb::exception& error) {
        std::cerr << "Ошибка при удалении таблицы \"" << tableName << "\": " << error.what() << std::endl;
    }
}