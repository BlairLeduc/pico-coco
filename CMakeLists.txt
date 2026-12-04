# pico-coco — one source tree, two targets (design.md §6):
#   - the UF2 for the PicoCalc (default)
#   - a host test build that compiles src/core/ with the system compiler
#     and no Pico SDK, behind -DPICO_COCO_HOST=ON, run under CTest.
#
# The core building clean under -Wall -Wextra -Werror on both toolchains
# is the mechanism that keeps SDK dependencies from leaking downwards
# (EL §2.1).

cmake_minimum_required(VERSION 3.18)

option(PICO_COCO_HOST "Build the portable core and its host tests, with no Pico SDK" OFF)

# Every fixed capacity lives in src/core/config.h; nothing here duplicates one.
set(PICO_COCO_CORE_SOURCES
    src/core/acia6551.c
    src/core/ay8912.c
    src/core/bus.c
    src/core/cart.c
    src/core/cas.c
    src/core/cassette.c
    src/core/coco.c
    src/core/fieldlog.c
    src/core/jvc.c
    src/core/keylayout.c
    src/core/keymap_picocalc.c
    src/core/keymatrix.c
    src/core/mc6809.c
    src/core/mc6821.c
    src/core/mc6847.c
    src/core/mc6847_font.c
    src/core/mc6847_font_t1.c
    src/core/mfmdisk.c
    src/core/pcm.c
    src/core/drivesnd.c
    src/core/wav.c
    src/core/present.c
    src/core/romset.c
    src/core/rsdos.c
    src/core/settings.c
    src/core/sam6883.c
    src/core/smartwatch.c
    src/core/sp0256.c
    src/core/ssc.c
    src/core/sha1.c
    src/core/snappool.c
    src/core/snapshot.c
    src/core/tape.c
    src/core/status.c
    src/core/dirlist.c
    src/core/textpage.c
    src/core/tms7000.c
    src/core/wd1793.c
)

set(PICO_COCO_WARNINGS -Wall -Wextra -Werror)

# The indexed decoder called rather than inlined into each opcode. On since
# M2's gate: 34 KiB of interpreter in SRAM at tier 2 against 88, within
# design.md §16's budget, for 6-8 % more host cycles an instruction; and
# 63 % of core 0 on the mix at tier 0 against 101 % (design.md §7.5).
option(PICO_COCO_IDX_OUTLINE "The CPU's indexed decoder out of line" ON)
if (PICO_COCO_IDX_OUTLINE)
    set(PICO_COCO_IDX_OUTLINE_ON 1)
else()
    set(PICO_COCO_IDX_OUTLINE_ON 0)
endif()

# The core as a library both targets link. Headers only while it has no
# sources; a STATIC library, built with our warnings, once it has.
function(pico_coco_core_library)
    if (PICO_COCO_CORE_SOURCES)
        add_library(pico_coco_core STATIC ${PICO_COCO_CORE_SOURCES})
        target_include_directories(pico_coco_core PUBLIC src/core)
        target_compile_options(pico_coco_core PRIVATE ${PICO_COCO_WARNINGS})
        target_compile_definitions(pico_coco_core PRIVATE
            PICO_COCO_IDX_OUTLINE=${PICO_COCO_IDX_OUTLINE_ON})
        # The panel's curve (mc6847.c) takes log and pow: glibc keeps them
        # in libm, which macOS links without being asked. The SDK's own
        # link brings them on the board.
        if (PICO_COCO_HOST)
            target_link_libraries(pico_coco_core PUBLIC m)
        endif()
    else()
        add_library(pico_coco_core INTERFACE)
        target_include_directories(pico_coco_core INTERFACE src/core)
    endif()
endfunction()

# M2's workloads, shared by the host test and the bench firmware
# (design.md §7.5). Portable like the core, and the slow path's owner.
function(pico_coco_bench_library)
    add_library(pico_coco_bench STATIC src/bench/bench.c)
    target_include_directories(pico_coco_bench PUBLIC src/bench)
    target_link_libraries(pico_coco_bench PUBLIC pico_coco_core)
    target_compile_options(pico_coco_bench PRIVATE ${PICO_COCO_WARNINGS})
endfunction()

if (PICO_COCO_HOST)
    project(pico_coco_host C)
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_C_EXTENSIONS OFF)

    pico_coco_core_library()
    pico_coco_bench_library()
    # The archive's survey of what titles read (design.md §11.3): the
    # host's, for tools/coco-corpus; the firmware leaves it out.
    target_compile_definitions(pico_coco_core PRIVATE COCO_SURVEY=1)

    enable_testing()
    add_subdirectory(test/host)

    # The trace diff's own half (design.md §15.2): a tool, not a test,
    # run by tools/trace/trace-coco.sh beside XRoar.
    add_executable(coco-trace tools/trace/coco-trace.c test/host/guest.c)
    target_link_libraries(coco-trace PRIVATE pico_coco_core)
    target_include_directories(coco-trace PRIVATE test/host)
    target_compile_options(coco-trace PRIVATE ${PICO_COCO_WARNINGS})
    target_compile_definitions(coco-trace PRIVATE
        PICO_COCO_DEFAULT_ROMS="${PROJECT_SOURCE_DIR}/roms")

    # The host's half of the board's 150-field check (design.md §15.5):
    # the same loop as core 0's, printing the same lines.
    add_executable(coco-fields tools/coco-fields.c test/host/guest.c)
    target_link_libraries(coco-fields PRIVATE pico_coco_core)
    target_include_directories(coco-fields PRIVATE test/host)
    target_compile_options(coco-fields PRIVATE ${PICO_COCO_WARNINGS})
    target_compile_definitions(coco-fields PRIVATE
        PICO_COCO_DEFAULT_ROMS="${PROJECT_SOURCE_DIR}/roms")

    # The archive run (design.md §15.4): tools/archive-run.sh builds it
    # optimised in a directory of its own.
    add_executable(coco-corpus tools/coco-corpus.c test/host/guest.c test/host/frame_ppm.c)
    target_link_libraries(coco-corpus PRIVATE pico_coco_core)
    target_include_directories(coco-corpus PRIVATE test/host)
    target_compile_options(coco-corpus PRIVATE ${PICO_COCO_WARNINGS})
    target_compile_definitions(coco-corpus PRIVATE
        PICO_COCO_DEFAULT_ROMS="${PROJECT_SOURCE_DIR}/roms")
else()
    # One pico2 image for every RP2350 board (design.md §4, D3).
    if (NOT DEFINED PICO_BOARD)
        set(PICO_BOARD pico2)
    endif()
    if (NOT DEFINED PICO_PLATFORM AND PICO_BOARD STREQUAL "pico2")
        set(PICO_PLATFORM rp2350)
    endif()

    include(cmake/pico_sdk_import.cmake)

    project(pico_coco C CXX ASM)
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_CXX_STANDARD 17)

    pico_sdk_init()

    pico_coco_core_library()
    pico_coco_bench_library()

    # The firmware's version, git describe --always --dirty, for the
    # banner and the About page (design.md §14). A target that always
    # runs, so it is taken at build time; the header only changes when
    # the text does.
    set(PICO_COCO_GENERATED ${CMAKE_BINARY_DIR}/generated)
    add_custom_target(pico_coco_version ALL
        COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}
                -DOUT=${PICO_COCO_GENERATED}/pico_coco_version.h
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake
        BYPRODUCTS ${PICO_COCO_GENERATED}/pico_coco_version.h
        COMMENT "pico-coco: version from git describe"
        VERBATIM)

    # PICO_COCO_UART=OFF is the build that ships: nothing on UART1, so GP4
    # and GP5 are free. ON, the default, is the development build, which
    # uart-log.sh and flash.sh's checks need (design.md D7,
    # hardware-notes.md §2.7).
    option(PICO_COCO_UART "Log over the debug UART (development)" ON)
    if (PICO_COCO_UART)
        set(PICO_COCO_UART_ON 1)
    else()
        set(PICO_COCO_UART_ON 0)
    endif()

    # Which debug UART: 1 is UART1 on GP4/GP5, D7's default; 0 is UART0 on
    # GP2/GP3 through UART_AUX, for a board with a DS3231 on i2c0 at
    # GP4/GP5 (hardware-notes.md §1.1).
    set(PICO_COCO_UART_PORT 1 CACHE STRING "Debug UART: 1 = GP4/GP5, 0 = GP2/GP3")
    if (PICO_COCO_UART_PORT STREQUAL "1")
        set(PICO_COCO_UART_TX 4)
        set(PICO_COCO_UART_RX 5)
    elseif (PICO_COCO_UART_PORT STREQUAL "0")
        set(PICO_COCO_UART_TX 2)
        set(PICO_COCO_UART_RX 3)
    else()
        message(FATAL_ERROR "PICO_COCO_UART_PORT is 0 or 1, not ${PICO_COCO_UART_PORT}")
    endif()

    # The DS3231 on i2c0 at GP4/GP5, the SmartWatch's time (design.md
    # §12.7): read in a build that leaves those pins free, the release
    # build and the UART0 one.
    if (NOT PICO_COCO_UART OR PICO_COCO_UART_PORT STREQUAL "0")
        set(PICO_COCO_DS3231_ON 1)
    else()
        set(PICO_COCO_DS3231_ON 0)
    endif()

    # How much of the core's hot path runs from SRAM (src/core/hot.h). 2
    # since M2's gate: the mix took 101 % of core 0 at tier 0 and 13 % at
    # tier 2 (design.md §7.5, docs/milestones.md); M11 measures it again
    # with core 1 presenting. A build directory configured before keeps
    # its cached value until it is passed once (hardware-notes.md §9.8).
    set(PICO_COCO_RAM_TIER 2 CACHE STRING "Hot-code SRAM tier, 0-2 (src/core/hot.h)")
    if (PICO_COCO_CORE_SOURCES)
        # The core library needs it too: that is where the marked functions are.
        target_compile_definitions(pico_coco_core PRIVATE PICO_COCO_RAM_TIER=${PICO_COCO_RAM_TIER})
    endif()

    get_filename_component(PICO_COCO_TOOLCHAIN_BIN ${CMAKE_C_COMPILER} DIRECTORY)
    find_program(PICO_COCO_SIZE arm-none-eabi-size HINTS ${PICO_COCO_TOOLCHAIN_BIN} REQUIRED)

    # What every image shares: the port's include path, the version, the
    # UART, the tier, the clocks, and its size printed on every build.
    function(pico_coco_firmware target)
        target_include_directories(${target} PRIVATE src/port ${PICO_COCO_GENERATED})
        target_compile_options(${target} PRIVATE ${PICO_COCO_WARNINGS})
        add_dependencies(${target} pico_coco_version)

        # clk_peri does not follow clk_sys by default; the SPI baud and the
        # audio carrier are re-applied in code as well (hardware-notes.md §3).
        target_compile_definitions(${target} PRIVATE
            PICO_COCO_UART=${PICO_COCO_UART_ON}
            PICO_COCO_RAM_TIER=${PICO_COCO_RAM_TIER}
            PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK=1
            # 115200 8-N-1 on the pins chosen above (hardware-notes.md §1.1,
            # §2.7); the SDK picks UART_AUX for GP2/GP3 itself.
            PICO_DEFAULT_UART=${PICO_COCO_UART_PORT}
            PICO_DEFAULT_UART_TX_PIN=${PICO_COCO_UART_TX}
            PICO_DEFAULT_UART_RX_PIN=${PICO_COCO_UART_RX}
        )

        target_link_libraries(${target}
            pico_coco_core
            pico_stdlib
            pico_status_led
            pico_unique_id
            hardware_adc
            hardware_clocks
            hardware_vreg
        )

        pico_enable_stdio_uart(${target} ${PICO_COCO_UART_ON})
        pico_enable_stdio_usb(${target} 0)

        pico_add_extra_outputs(${target})

        # The image's size on every build (design.md §6, EL §2.1).
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${PICO_COCO_SIZE} $<TARGET_FILE:${target}>
            VERBATIM)
    endfunction()

    # FatFs is not in the tree (THIRD-PARTY.md). The SDK carries a copy for
    # TinyUSB, and ff.h includes "ffconf.h" from its own directory, so the
    # files are copied into the build tree beside our src/port/fatfs/ffconf.h
    # rather than compiled in place (which would find TinyUSB's config).
    set(PICO_COCO_FATFS_SRC ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source)
    set(PICO_COCO_FATFS_DIR ${CMAKE_BINARY_DIR}/fatfs)
    foreach(f ff.c ff.h ffunicode.c diskio.h)
        if (NOT EXISTS ${PICO_COCO_FATFS_SRC}/${f})
            message(FATAL_ERROR "pico-coco: FatFs ${f} not found in ${PICO_COCO_FATFS_SRC}")
        endif()
        configure_file(${PICO_COCO_FATFS_SRC}/${f} ${PICO_COCO_FATFS_DIR}/${f} COPYONLY)
    endforeach()
    configure_file(src/port/fatfs/ffconf.h ${PICO_COCO_FATFS_DIR}/ffconf.h COPYONLY)

    add_library(pico_coco_fatfs STATIC
        ${PICO_COCO_FATFS_DIR}/ff.c
        ${PICO_COCO_FATFS_DIR}/ffunicode.c
    )
    target_include_directories(pico_coco_fatfs PUBLIC ${PICO_COCO_FATFS_DIR})
    # Third-party code: built as it comes, without our -Werror.

    # The perf line above the picture (design.md §7.5, §9.6), on in the
    # development build; M9's settings take it over.
    option(PICO_COCO_PERF_LINE "Draw the perf line at the panel's top" ON)
    # The first fields' registers logged, to hold the board to
    # tools/coco-fields.c on the host (design.md §15.5). A scratch build.
    option(PICO_COCO_FIELD_LOG "Log the machine at the end of each of the first fields" OFF)
    # Sound on GP26/GP27 and core 0 paced on its queue (design.md §10).
    # OFF paces on the microsecond timer and leaves the PWM alone: the
    # control for audio's cost (EL §6.3).
    option(PICO_COCO_AUDIO "Sound on GP26/GP27, and pacing on its queue" ON)
    # A scratch build that masks core 0's interrupts for 9 ms every 250
    # fields, to force the audio's late refill path (EL §6.4).
    option(PICO_COCO_FORCE_LATE "Hold core 0's interrupts off now and then" OFF)
    # Unpaced while the tape's signal runs (design.md §12.3, EL §9.3). OFF
    # paces it: the control for turbo's measurement.
    option(PICO_COCO_TURBO "Run unpaced while the tape's signal runs" ON)
    foreach(opt PERF_LINE FIELD_LOG AUDIO FORCE_LATE TURBO)
        if (PICO_COCO_${opt})
            set(PICO_COCO_${opt}_ON 1)
        else()
            set(PICO_COCO_${opt}_ON 0)
        endif()
    endforeach()

    # The emulator (design.md §17 M7).
    add_executable(pico-coco
        src/port/audio.c
        src/port/board.c
        src/port/card.c
        src/port/carts.c
        src/port/core0.c
        src/port/core1.c
        src/port/diskio.c
        src/port/display.c
        src/port/dskio.c
        src/port/handoff.c
        src/port/kbd.c
        src/port/keymapio.c
        src/port/soundio.c
        src/port/lcd.c
        src/port/log.c
        src/port/main.c
        src/port/menu.c
        src/port/park.c
        src/port/piouart.c
        src/port/roms.c
        src/port/rtc.c
        src/port/sd.c
        src/port/serial.c
        src/port/settingsio.c
        src/port/southbridge.c
        src/port/storage.c
        src/port/snapio.c
        src/port/tapeio.c
    )
    pico_coco_firmware(pico-coco)
    # picocalc_shell.h, the shell's return call (design.md §14, D7).
    target_include_directories(pico-coco SYSTEM PRIVATE third_party/picocalc-shell)
    target_compile_definitions(pico-coco PRIVATE
        PICO_COCO_PERF_LINE=${PICO_COCO_PERF_LINE_ON}
        PICO_COCO_FIELD_LOG=${PICO_COCO_FIELD_LOG_ON}
        PICO_COCO_AUDIO=${PICO_COCO_AUDIO_ON}
        PICO_COCO_FORCE_LATE=${PICO_COCO_FORCE_LATE_ON}
        PICO_COCO_TURBO=${PICO_COCO_TURBO_ON}
        PICO_COCO_DS3231=${PICO_COCO_DS3231_ON})
    # The RS-232 pak has UART0 on GP0/GP1 in every build (design.md
    # §12.11). The UART0 development build's log, which shared it on
    # GP2/GP3, moves to a PIO UART on the same pins (piouart.h); the
    # bench, which has no pak, keeps stdio's UART.
    if (PICO_COCO_UART AND PICO_COCO_UART_PORT STREQUAL "0")
        set(PICO_COCO_LOG_PIO_ON 1)
        pico_enable_stdio_uart(pico-coco 0)
    else()
        set(PICO_COCO_LOG_PIO_ON 0)
    endif()
    pico_generate_pio_header(pico-coco ${CMAKE_CURRENT_SOURCE_DIR}/src/port/piouart.pio)
    target_compile_definitions(pico-coco PRIVATE
        PICO_COCO_LOG_PIO=${PICO_COCO_LOG_PIO_ON}
        PICO_COCO_LOG_TX=${PICO_COCO_UART_TX}
        PICO_COCO_LOG_RX=${PICO_COCO_UART_RX})
    target_link_libraries(pico-coco
        pico_coco_fatfs
        hardware_dma
        hardware_pio
        hardware_uart
        hardware_i2c
        hardware_powman
        hardware_pwm
        hardware_spi
        hardware_sync
        pico_multicore
    )

    # M2's bench: the 6809 alone, timed on the basic and mix workloads
    # (design.md §7.5, §17). One core, no LCD, keyboard or audio.
    # Since the PSRAM bench (pico-coco3 design.md §4, design.md §21.4),
    # each workload with the guest's memory in SRAM and then in the Plus
    # 2 W's PSRAM, at 150 MHz or, with PICO_COCO_BENCH_MHZ=300, 300 MHz:
    # the bench's alone, the emulator stays at 150 (D3). PICO_COCO_BENCH_CORE1
    # has core 1 read flash through the XIP cache meanwhile (HW §9.8).
    set(PICO_COCO_BENCH_MHZ 150 CACHE STRING "The bench's clk_sys in MHz: 150 or 300")
    if (NOT PICO_COCO_BENCH_MHZ STREQUAL "150" AND NOT PICO_COCO_BENCH_MHZ STREQUAL "300")
        message(FATAL_ERROR "PICO_COCO_BENCH_MHZ is 150 or 300, not ${PICO_COCO_BENCH_MHZ}")
    endif()
    option(PICO_COCO_BENCH_CORE1 "Core 1 reads flash through the XIP cache during the bench" OFF)
    if (PICO_COCO_BENCH_CORE1)
        set(PICO_COCO_BENCH_CORE1_ON 1)
    else()
        set(PICO_COCO_BENCH_CORE1_ON 0)
    endif()
    add_executable(pico-coco-bench
        src/port/board.c
        src/port/bench_main.c
        src/port/benchmem.c
    )
    pico_coco_firmware(pico-coco-bench)
    target_link_libraries(pico-coco-bench pico_coco_bench
        hardware_psram hardware_xip_cache hardware_flash pico_multicore)
    target_compile_definitions(pico-coco-bench PRIVATE
        PICO_COCO_IDX_OUTLINE=${PICO_COCO_IDX_OUTLINE_ON}
        PICO_COCO_BENCH_MHZ=${PICO_COCO_BENCH_MHZ}
        PICO_COCO_BENCH_CORE1=${PICO_COCO_BENCH_CORE1_ON})
endif()
