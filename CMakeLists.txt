cmake_minimum_required(VERSION 3.5)

project(cls)

add_executable(cls src/main.c)

target_sources(cls
PRIVATE
src/main.c
PUBLIC
	FILE_SET headers
	TYPE HEADERS
	BASE_DIRS
		include
	FILES
    include/libs.h
)
