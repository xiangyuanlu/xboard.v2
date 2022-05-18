set(TARGET_NAME "sqlite3")

add_library(${TARGET_NAME})

target_include_directories(${TARGET_NAME} PUBLIC "./")
target_sources(${TARGET_NAME} PRIVATE
        "sqlite3.c"
)


