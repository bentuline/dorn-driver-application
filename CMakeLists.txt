cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dorn_driver_application)

target_sources(app PRIVATE
	src/main.c
	src/ble/dorn-service.c
	src/command/dorn-command.c
	src/protocol/dorn-protocol.c
	src/motor/dorn-motor.c
	src/motor/dorn-motor-logic.c
)

# One include dir per module folder.
target_include_directories(app PRIVATE
	src/error
	src/ble
	src/command
	src/protocol
	src/motor
)

# Treat warnings as errors for our own sources (not third-party / Zephyr core).
target_compile_options(app PRIVATE -Wall -Werror)
