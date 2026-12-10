cmake_minimum_required(VERSION 3.28.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mezzaout)

target_include_directories(app PRIVATE "../../src/")
target_include_directories(app PRIVATE "../Common/")
target_include_directories(app PRIVATE "src/")

file(GLOB SRC_FILES CONFIGURE_DEPENDS 
    "src/*.c" 
    "../Common/*.c" 
)
target_sources(app PRIVATE ${SRC_FILES})

# Reuse the real CRC8 implementation shared with the legacy Arduino
# Opta Controller/Expansion code instead of re-implementing it.
target_sources(app PRIVATE "../../src/OptaCrc.cpp")
