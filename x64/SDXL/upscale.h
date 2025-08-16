#ifndef _INCLUDED_UPSCALE_H_
#define _INCLUDED_UPSCALE_H_

#include "utils.h"

typedef enum _eUPSCALE_TYPE
{
	UPSCALE_TYPE_REAL_ESRGAN,
	UPSCALE_TYPE_SWINIR,
	NUM_UPSCALE_TYPE
} eUPSCALE_TYPE;

#ifdef __cplusplus
extern "C" {
#endif

extern void GetUpscaleImagesCommand(
	eUPSCALE_TYPE type,
	const char* input_directory_path,
	const char* output_direcotry_path,
	const char* python_path,
	const char* scripts_path,
	int input_image_size,
	int output_image_size,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_UPSCALE_H_ */
