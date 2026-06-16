/**
 * @file dorn-error.h
 * @brief Project-wide error codes returned by dorn module functions.
 */

#ifndef DORN_ERROR_H
#define DORN_ERROR_H

/**
 * @brief Status returned by functions that can fail.
 *
 * Error_None is 0 so success is falsy and the trailing ERROR_COUNT bounds the
 * range for iteration/validation.
 */
typedef enum {

	Error_None = 0,
	Error_NotReady,
	Error_Hardware,
	Error_BadParameter,
	Error_NoMemory,
	ERROR_COUNT

} Error;

#endif /* DORN_ERROR_H */
