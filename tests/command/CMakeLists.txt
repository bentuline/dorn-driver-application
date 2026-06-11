cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(command_test)

# command.c + protocol.c under test, against a fake motor backend.
target_sources(app PRIVATE
	src/main.c
	src/fake_motor.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/command.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/protocol.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../src/motor_logic.c
)
target_include_directories(app PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/../../src
)
