
set(iec61850_client_example1_SRCS
        Report.cpp Report.h main.cpp Model.cpp Model.h Dataset.cpp Dataset.h Connection.cpp Connection.h ReportPool.cpp ReportPool.h Board.cpp Board.h tarball.cpp tarball.h)

IF(MSVC)
    set_source_files_properties(${iec61850_client_example1_SRCS}
            PROPERTIES LANGUAGE CXX)
ENDIF(MSVC)

add_executable(iec61850_client_example1
        ${iec61850_client_example1_SRCS}
        )

target_link_libraries(iec61850_client_example1
        iec61850
        )
