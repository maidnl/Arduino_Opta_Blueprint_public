# Copyright (c) 2026 Arduino SA
#
# SPDX-License-Identifier: Apache-2.0
#
# Sysbuild extension for the MezzaIn application.
#
# MezzaIn (main MCU) and MezzaInSub (SPI co-processor MCU) run on two
# instances of the same microcontroller (see
# zephyr/boards/arduino/mezza_in/). This file is picked up automatically by
# sysbuild (see share/sysbuild/cmake/modules/sysbuild_extensions.cmake,
# sysbuild_add_subdirectory()) when building the MezzaIn application with
# `west build --sysbuild`, and adds:
#   - the MezzaInSub application as a second image, built for its own board
#     (arduino_mezza_in_sub)
#   - a dedicated MCUboot instance for MezzaInSub, in addition to the
#     MCUboot instance sysbuild already builds for MezzaIn itself
#     (via SB_CONFIG_BOOTLOADER_MCUBOOT, see sysbuild.conf)
#
# As a result, a single sysbuild invocation configures, builds and flashes
# both MCUs, each with its own bootloader + application image pair.

set(MEZZAINSUB_IMAGE MezzaInSub)
set(MEZZAINSUB_BOARD arduino_mezza_in_sub)

# --- MezzaInSub application image -------------------------------------------
ExternalZephyrProject_Add(
  APPLICATION ${MEZZAINSUB_IMAGE}
  SOURCE_DIR ${APP_DIR}/../MezzaInSub
  BOARD ${MEZZAINSUB_BOARD}
)

add_dependencies(${DEFAULT_IMAGE} ${MEZZAINSUB_IMAGE})
sysbuild_add_dependencies(CONFIGURE ${DEFAULT_IMAGE} ${MEZZAINSUB_IMAGE})

# --- MCUboot instance for MezzaInSub -----------------------------------------
# Mirrors what share/sysbuild/images/bootloader/CMakeLists.txt does for the
# main (DEFAULT_IMAGE) MCUboot instance, targeting the co-processor board
# instead.
if(SB_CONFIG_BOOTLOADER_MCUBOOT)
  set(MEZZAINSUB_MCUBOOT_IMAGE mcuboot_sub)

  ExternalZephyrProject_Add(
    APPLICATION ${MEZZAINSUB_MCUBOOT_IMAGE}
    SOURCE_DIR ${ZEPHYR_MCUBOOT_MODULE_DIR}/boot/zephyr/
    BOARD ${MEZZAINSUB_BOARD}
    APP_TYPE BOOTLOADER
  )

  # Place MCUboot first in the list, to ensure it is configured/flashed
  # before the MezzaInSub application.
  sysbuild_add_dependencies(CONFIGURE ${MEZZAINSUB_IMAGE} ${MEZZAINSUB_MCUBOOT_IMAGE})
  sysbuild_add_dependencies(FLASH ${MEZZAINSUB_IMAGE} ${MEZZAINSUB_MCUBOOT_IMAGE})

  set_target_properties(${MEZZAINSUB_MCUBOOT_IMAGE} PROPERTIES
    MCUBOOT_FOOTER_UPDATE_IMAGES ${MEZZAINSUB_IMAGE}
  )

  sysbuild_mcuboot_resolve_signature_key_files(
    mezzainsub_resolved_key_files "${SB_CONFIG_BOOT_SIGNATURE_KEY_FILE}"
  )
  set_config_string(${MEZZAINSUB_MCUBOOT_IMAGE} CONFIG_BOOT_SIGNATURE_KEY_FILE
    "${mezzainsub_resolved_key_files}"
  )
endif()
