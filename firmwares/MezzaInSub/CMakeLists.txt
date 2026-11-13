cmake_minimum_required(VERSION 3.28.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mezzainsub)

target_include_directories(app PRIVATE "../../src/")

file(GLOB SRC_FILES CONFIGURE_DEPENDS 
    "src/*.c" 
)

target_sources(app PRIVATE ${SRC_FILES})
