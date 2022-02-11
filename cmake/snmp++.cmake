include(FetchContent)

FetchContent_Declare(
    snmp++ 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/snmp++-3.4.8
)

FetchContent_MakeAvailable(snmp++)