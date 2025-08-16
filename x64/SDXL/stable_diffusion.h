#ifndef _INCLUDED_STABLE_DIFFUSION_H_
#define _INCLUDED_STABLE_DIFFUSION_H_

#include "../../plug_in.h"
#include "extention.h"
#include "lora_training.h"

#define OUTPUT_MINIMUM_SIZE 16
#define OUTPUT_MAXIMUM_SIZE 1024
#define MINIMUM_GENERATE 1
#define MAXIMUM_GENERATE 16
#define MINIMUM_STEPS 1
#define MAXIMUM_STEPS 100
#define MINIMUM_CFG_SCALE 1
#define MAXIMUM_CFG_SCALE 30
#define MINIMUM_CLIP_SKIP 0
#define MAXIMUM_CLIP_SKIP 20
#define IMAGE_VIEW_SIZE 512

#define STABLE_DIFFUSION_MAX_IMAGE_SIZE 512

typedef enum _eSTABLE_DIFFUSION_TYPE
{
	STABLE_DIFFUSION_TYPE_TXT2IMG,
	STABLE_DIFFUSION_TYPE_IMG2IMG,
	STABLE_DIFFUSION_TYPE_INPAINT
} eSTABLE_DIFFUSION_TYPE;

typedef enum _eSTABLE_DIFFUSION_DEVICE
{
	STABLE_DIFFUSION_DEVICE_CUDA,
	STABLE_DIFFUSION_DEVICE_CPU,
	STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING
} eSTABLE_DIFFUSION_DEVICE;

typedef enum _eSTABLE_DIFFUSION_INPUT_PIXELS_SOURCE
{
	STABLE_DIFFUSION_INPUT_PIXELS_SOURCE_FROM_CANVAS,
	STABLE_DIFFUSION_INPUT_PIXELS_SOURCE_FROM_LAYER
} eSTABLE_DIFFUSION_INPUT_PIXELS_SOURCE;

typedef enum _eSTABLE_DIFFUSION_INPUT_TYPE
{
	STABLE_DIFFUSION_INPUT_TYPE_CANVAS,
	STABLE_DIFFUSION_INPUT_TYPE_LAYER,
	STABLE_DIFFUSION_INPUT_TYPE_FILE,
	NUM_STABLE_DIFFUSION_INPUT_TYPE
} eSTABLE_DIFFUSION_INPUT_TYPE;

typedef enum _eSTABLE_DIFFUSION_SCHEDULER_TYPE
{
	STABLE_DIFFUSION_SCHEDULER_TYPE_DPM_PLUSPLUS_2M_KARRAS,
	STABLE_DIFFUSION_SCHEDULER_TYPE_DDIM,
	STABLE_DIFFUSION_SCHEDULER_TYPE_PNDM,
	STABLE_DIFFUSION_SCHEDULER_TYPE_EULER,
	NUM_STABLE_DIFFUSION_SCHEDULER_TYPE
} eSTABLE_DIFFUSION_SCHEDULER_TYPE;

typedef enum _eSTABLE_DIFFUSION_STATUS
{
	STABLE_DIFFUSION_STATUS_SUCCESS,
	STABLE_DIFFUSION_STATUS_INVALID_GENERATE_TYPE,
	STABLE_DIFFUSION_STATUS_INVALID_INPUT_PATH,
	STABLE_DIFFUSION_STATUS_INVALID_MASK_PATH,
	STABLE_DIFFUSION_STATUS_INVALID_OUTPUT_PATH,
	STABLE_DIFFUSION_STATUS_NO_INPUT_PIXELS,
	STABLE_DIFFUSION_STATUS_WRITE_INPUT_FILE_ERROR,
	STABLE_DIFFUSION_STATUS_INVALID_MODEL_PATH,
	STABLE_DIFFUSION_STATUS_OPEN_SCRIPT_ERROR,
	STABLE_DIFFUSION_STATUS_INVALID_PROMPT,
	STABLE_DIFFUSION_STATUS_GENERATING_ERROR
} eSTABLE_DIFFUSION_STATUS;

typedef struct _STABLE_DIFFUSION_PLUGIN_DATA
{
	eSTABLE_DIFFUSION_TYPE generate_type;
	eSTABLE_DIFFUSION_DEVICE device;
	eSTABLE_DIFFUSION_INPUT_TYPE input_image_type;
	char *scheduler;
	const char *model_file_path;
	const char *vae_file_path;
	const char *python_path;
	const char *scripts_path;
	int image_size;
	int image_width;
	int image_height;
	int mask_stride;
	int num_steps;
	int num_generate;
	int seed;
	int clip_skip;
	FLOAT_T strength;
	FLOAT_T cfg_scale;
	char *prompt, *negative_prompt;
	LAYER *input_layer;
	LAYER *mask_layer;
	uint8 *input_pixels;
	uint8 *mask_pixels;
	const char *input_image_path;
	const char *mask_image_path;
	const char *stable_diffusion_path;
	const char *output_directory_path;
	const char *diffusers_directory_path;
	int safety_check;
	int python_initialized;
	STABLE_DIFFUSION_EXTENTION extention;
	LORA_TRAINING lora_training;
	APPLICATION *app;
} STABLE_DIFFUSION_PLUGIN_DATA;

#ifdef __cplusplus
extern "C" {
#endif

extern void InitializeStableDiffusionPlugin(
	STABLE_DIFFUSION_PLUGIN_DATA* stable_diffusion,
	const char* input_image_path,
	const char* mask_image_path,
	const char* stable_diffusion_path,
	const char* python_path,
	const char* script_path,
	const char* output_directory_path,
	const char* model_file_path,
	const char* diffusers_directory_path,
	const char* control_net_directory_path,
	const char* vae_directory_path,
	APPLICATION* app
);

extern void ReleaseStableDiffusionPlugin(STABLE_DIFFUSION_PLUGIN_DATA* stable_diffusion);

extern void GetStableDiffusionCommand(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
);

extern void AddStableDiffusionHistory(
	DRAW_WINDOW* canvas,
	STABLE_DIFFUSION_PLUGIN_DATA* stable_diffusion,
	LAYER* previous_layer,
	LAYER** new_layers,
	uint8** png_datas,
	size_t* png_data_lengths,
	int num_layers,
	const char* plug_in_name
);

extern void StableDiffusionReadInitializeFile(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	const char* file_path,
	int* window_width,
	int* window_height
);

extern void StableDiffusionWriteInitializeFile(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	const char* file_path,
	int window_width,
	int window_height
);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_STABLE_DIFFUSION_H_ */
