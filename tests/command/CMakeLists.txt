cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(command_test)

# dorn-command.c + dorn-protocol.c under test, against a fake motor backend.
target_sources(app PRIVATE
	src/main.c
	src/fake-dorn-motor.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/command/dorn-command.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/protocol/dorn-protocol.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/motor/dorn-motor-logic.c
)
target_include_directories(app PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/error
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/command
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/protocol
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/motor
)
