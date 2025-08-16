#ifndef _INCLUDED_EXTENTION_H_
#define _INCLUDED_EXTENTION_H_

#include "utils.h"

#define CANNY_DEFAULT_LOWER_THRESHOLD 100
#define CANNY_DEFAULT_HIGHER_THRESHOLD 200
#define TAGGER_DEFAULT_THRESHOLD 0.5

typedef enum _eSTABLE_DIFFUSION_CONTROL_NET
{
	STABLE_DIFFUSION_CONTROL_NET_CANNY,
	STABLE_DIFFUSION_CONTROL_NET_OPENPOSE,
	STABLE_DIFFUSION_CONTROL_NET_ANY_TEST,
	NUM_STABLE_DIFFUSION_CONTROL_NET
} eSTABLE_DIFFUSION_CONTROL_NET;

typedef struct _CANNY_SETTING
{
	int enabled;
	const char *model_file_path;
	FLOAT_T conditioning_scale;
	int lower_threshold, higher_threshold;
} CANNY_SETTING;

typedef struct _OPENPOSE_SETTING
{
	int enabled;
	const char *model_file_path;
	FLOAT_T conditioning_scale;
} OPENPOSE_SETTING;

typedef struct _ANY_TEST_SETTING
{
	int enabled;
	const char *model_file_path;
	FLOAT_T conditioning_scale;
} ANY_TEST_SETTING;

typedef struct _CONTROL_NET_SETTING
{
	CANNY_SETTING canny_setting;
	OPENPOSE_SETTING openpose_setting;
	ANY_TEST_SETTING any_test_setting;
	const char *model_directory_path;
	unsigned char *input_pixel_data;
	int image_width, image_height;
	void *source_layer;
	int reference_only_enable;
	unsigned char *reference_pixel_data;
	int reference_width, reference_height;
} CONTROL_NET_SETTING;

typedef struct _EASY_NEGATIVE_SETTING
{
	int enabled;
	char *model_file_path;
} EASY_NEGATIVE_SETTING;

typedef struct _VAE_SETTING
{
	int enabled;
	char *model_file_path;
	char *model_directory_path;
} VAE_SETTING;

typedef enum _eTAGGER_TYPE
{
	TAGGER_TYPE_DEEP_DANBOORU,
	TAGGER_TYPE_WD,
	NUM_TAGGER_TYPE
} eTAGGER_TYPE;

typedef struct _TAGGER_SETTING
{
	eTAGGER_TYPE type;
	FLOAT_T threshold;
	uint8 *image_pixels;
	int image_width, image_height, image_stride;
	void *source_layer;
} TAGGER_SETTING;

typedef struct _LORA_SETTING
{
	int enabled;
	char *model_file_path;
} LORA_SETTING;

typedef struct _STABLE_DIFFUSION_EXTENTION
{
	char *python_path;
	CONTROL_NET_SETTING control_net_setting;
	EASY_NEGATIVE_SETTING easy_negative_setting;
	VAE_SETTING vae_setting;
	LORA_SETTING lora_setting;
	TAGGER_SETTING tagger_setting;
	const char *input_directory;
} STABLE_DIFFUSION_EXTENTION;

typedef struct _STABLE_DIFFUSION_LINE_ART
{
	eTAGGER_TYPE tagger_type;
	char *prompt;
	char *negative_prompt;
	FLOAT_T conditioning_scale;
	FLOAT_T lora_scale;
	const char *model_file_path;
	const char *lora_file_path;
	unsigned char *input_pixel_data;
	int image_width, image_height;
	void *source_layer;
} STABLE_DIFFUSION_LINE_ART;

#ifdef __cplusplus
extern "C" {
#endif

extern void InitializeStableDiffusionExtention(
	STABLE_DIFFUSION_EXTENTION* extention_data,
	const char* python_path,
	const char* control_net_model_directory,
	const char* vae_model_directory,
	const char* input_directory,
	void* active_layer
);
extern void ReleaseStableDiffsionExtention(STABLE_DIFFUSION_EXTENTION* extention_data);
extern void AddStableDiffusionExtentionCommand(
	STABLE_DIFFUSION_EXTENTION* extention_data,
	ARGUMENTS* arguments,
	char* option_buffer
);
extern void GetTaggerCommand(
	STABLE_DIFFUSION_EXTENTION* extention,
	const char* python_path,
	const char* script_path,
	const char* image_file_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
);
extern void GetCaptioningTaggerCommand(
	TAGGER_SETTING* setting,
	const char* python_path,
	const char* script_path,
	const char* image_directory_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
);
extern void ReadStableDiffusionExtentionInitializeFile(STABLE_DIFFUSION_EXTENTION* data, const char* file_path);
extern void WriteStableDiffusioniExtentionInitializeFile(STABLE_DIFFUSION_EXTENTION* data, const char* file_path);

#ifdef __cplusplus
}
#endif

#endif	/* _INCLUDED_CONTROL_NET_H_ */
