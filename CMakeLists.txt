cmake_minimum_required(VERSION 3.15)
project(OdbDatabase LANGUAGES CXX)

# Санитайзеры
option(ENABLE_SANITIZERS "Enable Address and Undefined Behavior Sanitizers" OFF)

if(ENABLE_SANITIZERS)
    message(STATUS "Building with Address and Undefined Behavior Sanitizers")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address,undefined)
endif()

# =====================================================================
# 0. Инициализация и обработка опций
# =====================================================================

if(NOT DEFINED ODB_DATABASE_TYPE)
    set(ODB_DATABASE_TYPE "pgsql" CACHE STRING "Type of database" FORCE)
endif()

# Опция статической линковки ODB и системного рантайма (по умолчанию ON для MinGW)
if(MINGW)
    option(ODB_STATIC_LINK "Link ODB and runtime libraries statically" ON)
else()
    option(ODB_STATIC_LINK "Link ODB and runtime libraries statically" OFF)
endif()

# Выбираем тип базы данных
if(ODB_DATABASE_TYPE STREQUAL "pgsql")
    set(ODB_TARGET_NAME ODB::pgsql)   
    set(ODB_TYPE_DEFINE ODB_DATABASE_TYPE_PGSQL) 
elseif(ODB_DATABASE_TYPE STREQUAL "sqlite")
    set(ODB_TARGET_NAME ODB::sqlite)
    set(ODB_TYPE_DEFINE ODB_DATABASE_TYPE_SQLITE)
else()
    message(FATAL_ERROR "Unknown database type: '${ODB_DATABASE_TYPE}'. Supported types are: pgsql, sqlite")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Если включена статическая линковка в MinGW, заставляем find_library предпочитать .a перед .dll.a
if(ODB_STATIC_LINK AND MINGW)
    set(_ORIG_FIND_LIBRARY_SUFFIXES ${CMAKE_FIND_LIBRARY_SUFFIXES})
    set(CMAKE_FIND_LIBRARY_SUFFIXES ".a" ${CMAKE_FIND_LIBRARY_SUFFIXES})
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/")
file(GLOB CMAKE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/*.cmake")
foreach(FILE_PATH ${CMAKE_FILES})
    include(${FILE_PATH})
endforeach()

find_package(ODB REQUIRED COMPONENTS ${ODB_DATABASE_TYPE})

# Для SQLite при статической линковке также ищем саму библиотеку sqlite3 (libsqlite3.a)
set(_EXTRA_DB_LIBS "")
if(ODB_DATABASE_TYPE STREQUAL "sqlite")
    find_library(SQLITE3_LIBRARY NAMES sqlite3 libsqlite3)
    if(SQLITE3_LIBRARY)
        list(APPEND _EXTRA_DB_LIBS "${SQLITE3_LIBRARY}")
    endif()
endif()

# Возвращаем стандартные суффиксы поиска для остальных библиотек проекта (например, GTest или Qt)
if(ODB_STATIC_LINK AND MINGW)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ${_ORIG_FIND_LIBRARY_SUFFIXES})
endif()

# Используем базовую библиотеку ODB_LIBODB_LIBRARIES
if(NOT TARGET ODB::odb)
    add_library(ODB::odb INTERFACE IMPORTED)
    set_target_properties(ODB::odb PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${ODB_INCLUDE_DIRS}"
        INTERFACE_LINK_LIBRARIES "${ODB_LIBODB_LIBRARIES}"
    )
endif()

if(NOT TARGET ${ODB_TARGET_NAME})
    add_library(${ODB_TARGET_NAME} INTERFACE IMPORTED)
    
    if(ODB_DATABASE_TYPE STREQUAL "pgsql")
        set(_DB_DRIVER_LIBS "${ODB_PGSQL_LIBRARIES}")
    elseif(ODB_DATABASE_TYPE STREQUAL "sqlite")
        set(_DB_DRIVER_LIBS "${ODB_SQLITE_LIBRARIES}")
    endif()

    # При статической линковке оборачиваем драйвер в --whole-archive, чтобы линкер не вырезал регистрацию схемы БД
    if(ODB_STATIC_LINK AND MINGW AND _DB_DRIVER_LIBS MATCHES "\\.a$")
        set_target_properties(${ODB_TARGET_NAME} PROPERTIES
            INTERFACE_LINK_LIBRARIES "-Wl,--whole-archive;${_DB_DRIVER_LIBS};-Wl,--no-whole-archive;${_EXTRA_DB_LIBS};ODB::odb"
        )
    else()
        set_target_properties(${ODB_TARGET_NAME} PROPERTIES
            INTERFACE_LINK_LIBRARIES "${_DB_DRIVER_LIBS};${_EXTRA_DB_LIBS};ODB::odb"
        )
    endif()
endif()

if(NOT DEFINED ODB_DATABASE_DISABLE_TEST)
    option(ODB_DATABASE_DISABLE_TEST "Disable tests" FALSE)
endif()

find_unique_entities_database_dir(ENTIRES_PATHS)

# Список всех компилируемых файлов
set(ALL_ODB_SOURCES 
    "${CMAKE_CURRENT_BINARY_DIR}/Database-odb.cxx"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Database.cpp"
)

# =====================================================================
# 1. Генерация для базового файла Database.hpp
# =====================================================================
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Database-odb.cxx"
           "${CMAKE_CURRENT_BINARY_DIR}/Database-odb.hxx"
           "${CMAKE_CURRENT_BINARY_DIR}/Database-odb.ixx"
    COMMAND ${ODB_EXECUTABLE}
            --std c++20 --database ${ODB_DATABASE_TYPE} --generate-query --generate-schema --schema-format embedded
            -D${ODB_TYPE_DEFINE}            # <-- ДОБАВИТЬ ЭТУ СТРОКУ
            --output-dir "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${ODB_INCLUDE_DIRS}"
            -I "${CMAKE_CURRENT_SOURCE_DIR}/include"
            -I "${CMAKE_CURRENT_SOURCE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/Database.hpp"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/include/Database.hpp"
    VERBATIM
)
# =====================================================================
# 2. Динамическая генерация для сущностей из entities_database
# =====================================================================
file(GLOB HANDLER_ENTIRES_PATHS
     CONFIGURE_DEPENDS
     "${ENTIRES_PATHS}/*.hpp"
)

# Добавляем одб-шный заголовок для всех сущностей
set(ALL_ENTITIES_HEADER "${CMAKE_CURRENT_BINARY_DIR}/AllEntities-odb.hxx")
file(WRITE "${ALL_ENTITIES_HEADER}" "#pragma once\n\n")

foreach(header IN LISTS HANDLER_ENTIRES_PATHS)
    get_filename_component(name_we "${header}" NAME_WLE)

    file(APPEND "${ALL_ENTITIES_HEADER}" "#include \"${name_we}-odb.hxx\"\n")

    list(APPEND ALL_ODB_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/${name_we}-odb.cxx")
    
    add_custom_command(
        OUTPUT  "${CMAKE_CURRENT_BINARY_DIR}/${name_we}-odb.cxx"
                "${CMAKE_CURRENT_BINARY_DIR}/${name_we}-odb.hxx"
                "${CMAKE_CURRENT_BINARY_DIR}/${name_we}-odb.ixx"
        COMMAND ${ODB_EXECUTABLE}
                --std c++20 -d ${ODB_DATABASE_TYPE} --generate-query --generate-schema --schema-format embedded
                -D${ODB_TYPE_DEFINE}     
                --output-dir "${CMAKE_CURRENT_BINARY_DIR}"
                -I "${ODB_INCLUDE_DIRS}"
                -I "${CMAKE_CURRENT_SOURCE_DIR}/include" 
                -I "${CMAKE_CURRENT_SOURCE_DIR}" 
                -I "${ENTIRES_PATHS}"
                "${ENTIRES_PATHS}/${name_we}.hpp"
        DEPENDS "${ENTIRES_PATHS}/${name_we}.hpp" "${CMAKE_CURRENT_BINARY_DIR}/Database-odb.hxx"
        VERBATIM
    )
endforeach()

# =====================================================================
# 3. Таргеты, автогенерация карты инклюдов и их настройка
# =====================================================================
add_library(${PROJECT_NAME} STATIC ${ALL_ODB_SOURCES})

# Передаем тип базы данных в качестве константы
if(ODB_DATABASE_TYPE STREQUAL "pgsql")
    target_compile_definitions(${PROJECT_NAME} PUBLIC ODB_DATABASE_TYPE_PGSQL)
elseif(ODB_DATABASE_TYPE STREQUAL "sqlite")
    target_compile_definitions(${PROJECT_NAME} PUBLIC ODB_DATABASE_TYPE_SQLITE)
endif()

if(MSVC)
    target_compile_definitions(${PROJECT_NAME} PRIVATE ODB_COMPILER)
endif()

target_include_directories(${PROJECT_NAME} 
    PUBLIC 
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_BINARY_DIR}"
        "${ENTIRES_PATHS}"
        ${ODB_INCLUDE_DIRS}
)

# Важно: драйвер БД (${ODB_TARGET_NAME}) должен идти ПЕРЕД базовой библиотекой (ODB::odb) для линкера MinGW
target_link_libraries(${PROJECT_NAME} PUBLIC ${ODB_TARGET_NAME} ODB::odb)

# Гарантируем, что все *-odb.hxx сгенерируются ДО сканирования зависимостей в других таргетах
# (соберите ALL_ODB_HEADERS в цикле foreach по аналогии с ALL_ODB_SOURCES)
add_custom_target(${PROJECT_NAME}_codegen DEPENDS ${ALL_ODB_HEADERS})
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_codegen)

# Передаем -include только обычным C++ таргетам, игнорируя саму OdbDatabase и синтетические таргеты модулей C++20 (@cmake_cxx_std...)
target_compile_options(${PROJECT_NAME} INTERFACE
    "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<STREQUAL:$<TARGET_PROPERTY:NAME>,${PROJECT_NAME}>>,$<NOT:$<BOOL:$<TARGET_PROPERTY:CXX_MODULE_STD>>>>:-include;${ALL_ENTITIES_HEADER}>"
)

# Пробрасываем статическую линковку рантайма MinGW всем исполняемым файлам, использующим OdbDatabase
if(ODB_STATIC_LINK AND MINGW)
    target_link_options(${PROJECT_NAME} INTERFACE
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()

# =====================================================================
# 4. Тесты
# =====================================================================
if(NOT ODB_DATABASE_DISABLE_TEST)
    find_package(GTest CONFIG REQUIRED)
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
