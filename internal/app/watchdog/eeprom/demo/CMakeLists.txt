cmake_minimum_required (VERSION 3.11)
project (decrypt)

SET(CMAKE_C_FLAGS_RELEASE "$ENV{CFLAGS} -O2 -Wall -std=c99")

include_directories("../../")
include_directories("../")

SET(HEADER_FILES
	../../encrypt/Encrypt.h
	../../encrypt/EncryptPrivate.h
	../eeprom.h
	../i2cbusses.h
)

SET(SOURCE_FILES
	main.cc
	../../encrypt/Decrypt.cpp
	../eeprom.cc
	../i2cbusses.cc
)

#foreach(lib ${libs})
#	foreach(src_file ${${lib}_src})
#		set(${src_file} )
#		get_filename_component (PATH ${src_file} PATH)
#		string (REPLACE ${CMAKE_CURRENT_SOURCE_DIR} "" PATH ${PATH})
#		string (REPLACE / \\ PATH ${PATH})
#		source_group ("Source Files\\${PATH}" FILES ${src_file})
#	endforeach()
#
#	list(APPEND libsrc ${${lib}_src})
#endforeach()

ADD_EXECUTABLE(decrypt ${HEADER_FILES} ${SOURCE_FILES})

TARGET_LINK_LIBRARIES(decrypt ssl crypto)


