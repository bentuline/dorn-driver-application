/**
 * @file dorn-error.h
 * @brief Project-wide error codes returned by dorn module functions.
 */

#ifndef DORN_ERROR_H
#define DORN_ERROR_H

/**
 * @brief Status returned by functions that can fail.
 *
 * DornError_None is 0 so success is falsy and the trailing DORN_ERROR_COUNT bounds the
 * range for iteration/validation.
 */
typedef enum {

	DornError_None = 0,
	DornError_NotReady,
	DornError_Hardware,
	DornError_BadParameter,
	DornError_NoMemory,
	DORN_ERROR_COUNT

} DornError;

#endif /* DORN_ERROR_H */
