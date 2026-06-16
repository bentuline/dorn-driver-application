cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dorn_driver_application)

target_sources(app PRIVATE
	src/main.c
	src/command.c
	src/motor.c
	src/motor_logic.c
	src/protocol.c
)

# Treat warnings as errors for our own sources (not third-party / Zephyr core).
target_compile_options(app PRIVATE -Wall -Werror)


