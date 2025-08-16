#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#if defined _MSC_VER && _MSC_VER == 1500
# define inline __inline
#endif

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <zlib.h>
#include "stable_diffusion.h"
#include "extention.h"
#include "../../image_read_write.h"
#include "../../ini_file.h"
#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

void InitializeStableDiffusionPlugin(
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
)
{
#define DEFAULT_SIZE 512
#define DEFAULT_NUM_GENERATE 1
#define DEFAULT_NUM_STEPS 20
#define DEFAULT_STRENGTH 0.25
#define DEFAULT_CFG_SCALE 8

	DRAW_WINDOW *active = GetActiveDrawWindow(app);
	LAYER *active_layer = NULL;

	(void)memset(stable_diffusion, 0, sizeof(*stable_diffusion));

	stable_diffusion->image_size = DEFAULT_SIZE;
	stable_diffusion->num_generate = DEFAULT_NUM_GENERATE;
	stable_diffusion->num_steps = DEFAULT_NUM_STEPS;
	stable_diffusion->seed = -1;
	stable_diffusion->app = app;

	stable_diffusion->python_path = python_path;
	stable_diffusion->scripts_path = script_path;
	stable_diffusion->input_image_path = input_image_path;
	stable_diffusion->mask_image_path = mask_image_path;
	stable_diffusion->stable_diffusion_path = stable_diffusion_path;
	stable_diffusion->output_directory_path = output_directory_path;
	stable_diffusion->model_file_path = model_file_path;
	stable_diffusion->diffusers_directory_path = diffusers_directory_path;
	stable_diffusion->strength = DEFAULT_STRENGTH;
	stable_diffusion->cfg_scale = DEFAULT_CFG_SCALE;
	stable_diffusion->safety_check = TRUE;

	if(active != NULL)
	{
		stable_diffusion->input_layer = GetCanvasLayer(active);
		stable_diffusion->mask_layer = GetSelectionArea(active);
		stable_diffusion->input_pixels = (uint8*)malloc(
				stable_diffusion->image_size * 4 * stable_diffusion->image_size);
		UpdateInputImage(stable_diffusion);
		active_layer = active->active_layer;
	}
	else
	{
		stable_diffusion->image_width = stable_diffusion->image_height
			= DEFAULT_SIZE;
	}

	InitializeStableDiffusionExtention(&stable_diffusion->extention, python_path,
		control_net_directory_path, vae_directory_path, stable_diffusion->input_image_path, active_layer);
	InitializeLoraTraining(&stable_diffusion->lora_training);
}

void ReleaseStableDiffusionPlugin(STABLE_DIFFUSION_PLUGIN_DATA* stable_diffusion)
{
	if(stable_diffusion->python_initialized)
	{
		// Py_FinalizeEx();
	}
	free(stable_diffusion->input_pixels);

	ReleaseStableDiffsionExtention(&stable_diffusion->extention);
}

static void GetGenerateModeArgument(
	ARGUMENTS* arguments,
	eSTABLE_DIFFUSION_TYPE generate_type,
	int has_canny
)
{
	if(has_canny)
	{
		AddArgument(arguments, "generate-mode");
		AddArgument(arguments, "canny");
	}
	else
	{
	}
}

void GetStableDiffusionCommand(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
)
{
#define CONFIG_YAML_FILENAME "v1-inference.yaml"
	eSTABLE_DIFFUSION_STATUS status = STABLE_DIFFUSION_STATUS_SUCCESS;
	DRAW_WINDOW *canvas;
	char option[4096] = {0};
	int image_width, image_height;
	int image_size;
	FLOAT_T scale_image;
	uint8 *input_pixels = NULL;
	int canvas_width, canvas_height;
	const char *script_file_name;

	InitializeArguments(arguments);
	InitializePythonEnvironments(environments, data->python_path, data->scripts_path);

	canvas = GetActiveDrawWindow(data->app);

	script_file_name = "invoke_sdxl.py";

	(void)sprintf(option, "%s/python.exe", data->python_path);
	(void)AddArgument(arguments, option);
	(void)sprintf(option, "%s/%s", data->scripts_path, script_file_name);
	(void)AddArgument(arguments, option);

	// Front common setting
	if(data->prompt == NULL || *data->prompt == '\0')
	{
		status = STABLE_DIFFUSION_STATUS_INVALID_PROMPT;
		goto end;
	}
	(void)AddArgument(arguments, "--prompt");
	DeleteLineFieldCode(data->prompt);
	(void)sprintf(option, "%s", data->prompt);
	(void)AddArgument(arguments, option);

	if(data->negative_prompt != NULL && *data->negative_prompt != '\0')
	{
		(void)AddArgument(arguments, "--negative-prompt");
		DeleteLineFieldCode(data->negative_prompt);
		(void)sprintf(option, "\"%s\"", data->negative_prompt);
		(void)AddArgument(arguments, option);
	}

	(void)AddArgument(arguments, "--outdir");
	(void)sprintf(option, "%s", data->output_directory_path);
	ChangeBackSlash_to_Slash(option);
	(void)AddArgument(arguments, option);

	if(data->device == STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING)
	{
		if(data->image_size > STABLE_DIFFUSION_MAX_IMAGE_SIZE)
		{
			image_size = STABLE_DIFFUSION_MAX_IMAGE_SIZE;
		}
		else
		{
			image_size = data->image_size;
		}
	}
	else
	{
		image_size = data->image_size;
	}
	if(canvas != NULL)
	{
		canvas_width = GetDrawWindowWidth(canvas);
		canvas_height = GetDrawWindowHeight(canvas);
		if(canvas_width > canvas_height)
		{
			scale_image = (FLOAT_T)canvas_height / canvas_width;
			image_width = image_size;
			image_height = (int)(image_width * scale_image + 0.1);
		}
		else
		{
			scale_image = (FLOAT_T)canvas_width / canvas_height;
			image_height = image_size;
			image_width = (int)(image_height * scale_image + 0.1);
		}
	}
	else
	{
		image_width = image_height = image_size = data->image_size;
	}
#define IMAGE_SIZE_CONSTRAINT 8
	image_width += (IMAGE_SIZE_CONSTRAINT - (image_width % IMAGE_SIZE_CONSTRAINT)) % IMAGE_SIZE_CONSTRAINT;
	image_height += (IMAGE_SIZE_CONSTRAINT - (image_height % IMAGE_SIZE_CONSTRAINT)) % IMAGE_SIZE_CONSTRAINT;

	(void)AddArgument(arguments, "--W");
	(void)sprintf(option, "%d", image_width);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--H");
	(void)sprintf(option, "%d", image_height);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--scheduler-type");
	(void)sprintf(option, "%s", data->scheduler);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--guidance-scale");
	(void)sprintf(option, "%.1f", data->cfg_scale);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--clip-skip");
	(void)sprintf(option, "%d", data->clip_skip);
	(void)AddArgument(arguments, option);


	if(data->device == STABLE_DIFFUSION_DEVICE_CPU)
	{
		(void)AddArgument(arguments, "--device");
		(void)AddArgument(arguments, "cpu");
	}
	else if(data->device == STABLE_DIFFUSION_DEVICE_CUDA)
	{
		(void)AddArgument(arguments, "--device");
		(void)AddArgument(arguments, "cuda");
	}

	(void)AddArgument(arguments, "--num-generate");
	(void)sprintf(option, "%d", data->num_generate);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--num-steps");
	(void)sprintf(option, "%d", data->num_steps);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--seed");
	(void)sprintf(option, "%d", (data->seed < 0) ? time(NULL) : data->seed);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--format");
	(void)AddArgument(arguments, "png");

	(void)AddArgument(arguments, "--model");
	(void)sprintf(option, "%s", data->model_file_path);
	(void)AddArgument(arguments, option);

	if(data->safety_check)
	{
		(void)AddArgument(arguments, "--safety-check");
	}

	{
		FILE *check;
		char yaml_path[4096];
		char path_copy[4096];
		char *directory_name = NULL, *file_name = NULL, *path_pointer;

		(void)strcpy(path_copy, data->model_file_path);
		path_pointer = path_copy;
		while(*path_pointer != '\0')
		{
			if(*path_pointer == '/' || *path_pointer == '\\')
			{
				file_name = path_pointer + 1;
			}
			path_pointer++;
		}
		if(file_name != NULL)
		{
			char *extention = NULL;
			*(file_name-1) = '\0';
			directory_name = strdup(path_copy);
			path_pointer = file_name;
			while(*path_pointer != '\0')
			{
				if(*path_pointer == '.')
				{
					extention = path_pointer;
				}
				path_pointer++;
			}
			if(extention != NULL)
			{
				*extention = '\0';
			}
		}
		/*
		(void)sprintf(yaml_path, "%s/%s.yaml", directory_name, file_name);
		check = fopen(yaml_path, "r");
		if(check != NULL)
		{
			(void)AddArgument(arguments, "--convert-config-file");
			(void)sprintf(option, "\"%s\"", yaml_path);
			(void)AddArgument(arguments, option);
			(void)fclose(check);
		}
		else
		{
			(void)AddArgument(arguments, "--convert-config-file");
			(void)sprintf(option, "%s/" CONFIG_YAML_FILENAME "", data->scripts_path);
			(void)AddArgument(arguments, option);
		}
		*/
	}

	AddArgument(arguments, "--generate-mode");
	switch(data->generate_type)
	{
	case STABLE_DIFFUSION_TYPE_TXT2IMG:
		AddArgument(arguments, "t2i");
		break;
	case STABLE_DIFFUSION_TYPE_IMG2IMG:
		if(canvas == NULL)
		{
			status = STABLE_DIFFUSION_STATUS_NO_INPUT_PIXELS;
			goto end;
		}
		else
		{
			FILE *input_fp = fopen(data->input_image_path, "wb");
			uint8 *write_pixels;
			int i;
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			write_pixels = (uint8*)malloc(data->image_width * 4 * data->image_height);
			for(i=0; i<data->image_width * data->image_height; i++)
			{
				write_pixels[i*4+0] = data->input_pixels[i*4+2];
				write_pixels[i*4+1] = data->input_pixels[i*4+1];
				write_pixels[i*4+2] = data->input_pixels[i*4+0];
				write_pixels[i*4+3] = data->input_pixels[i*4+3];
			}
#else
			write_pixels = data->input_pixels;
#endif
			if(input_fp == NULL)
			{
				status = STABLE_DIFFUSION_STATUS_WRITE_INPUT_FILE_ERROR;
				goto end;
			}
			WritePNGStream(input_fp, fwrite, fflush, write_pixels, data->image_width,
							data->image_height, data->image_width * 4, 4, FALSE, Z_DEFAULT_COMPRESSION);
			(void)fclose(input_fp);
			if(write_pixels != data->input_pixels)
			{
				free(write_pixels);
			}
		}
		
		AddArgument(arguments, "i2i");

		(void)AddArgument(arguments, "--init-img");
		(void)sprintf(option, "%s", data->input_image_path);
		ChangeBackSlash_to_Slash(option);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--strength");
		(void)sprintf(option, "%lf", data->strength);
		(void)AddArgument(arguments, option);

		break;
	case STABLE_DIFFUSION_TYPE_INPAINT:
		if(canvas == NULL)
		{
			status = STABLE_DIFFUSION_STATUS_NO_INPUT_PIXELS;
			goto end;
		}
		else
		{
			FILE *input_fp = fopen(data->input_image_path, "wb");
			uint8 *write_pixels;
			int i, j;
			write_pixels = (uint8*)malloc(data->image_width * 4 * data->image_height);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			for(i=0; i<data->image_width * data->image_height; i++)
			{
				write_pixels[i*4+0] = data->input_pixels[i*4+2];
				write_pixels[i*4+1] = data->input_pixels[i*4+1];
				write_pixels[i*4+2] = data->input_pixels[i*4+0];
				write_pixels[i*4+3] = data->input_pixels[i*4+3];
			}
#endif
			if(input_fp == NULL)
			{
				status = STABLE_DIFFUSION_STATUS_WRITE_INPUT_FILE_ERROR;
				goto end;
			}
			WritePNGStream(input_fp, fwrite, fflush, write_pixels, data->image_width,
							data->image_height, data->image_width * 4, 4, FALSE, Z_DEFAULT_COMPRESSION);
			(void)fclose(input_fp);

			input_fp = fopen(data->mask_image_path, "wb");
			if(input_fp == NULL)
			{
				status = STABLE_DIFFUSION_STATUS_WRITE_INPUT_FILE_ERROR;
				goto end;
			}

			for(i=0; i<data->image_height; i++)
			{
				for(j=0; j<data->image_width; j++)
				{
					write_pixels[i*data->image_width*4 + j*4 + 0] = data->mask_pixels[data->mask_stride*i + j];
					write_pixels[i*data->image_width*4 + j*4 + 1] = data->mask_pixels[data->mask_stride*i + j];
					write_pixels[i*data->image_width*4 + j*4 + 2] = data->mask_pixels[data->mask_stride*i + j];
					write_pixels[i*data->image_width*4 + j*4 + 3] = 0xFF;
				}
			}
			WritePNGStream(input_fp, fwrite, fflush, write_pixels, data->image_width,
				data->image_height, data->image_width * 4, 4, FALSE, Z_DEFAULT_COMPRESSION);
			(void)fclose(input_fp);
			free(write_pixels);
		}
		
		AddArgument(arguments, "inpaint");

		(void)AddArgument(arguments, "--init-img");
		(void)sprintf(option, "%s", data->input_image_path);
		ChangeBackSlash_to_Slash(option);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--mask-img");
		(void)sprintf(option, "%s", data->mask_image_path);
		ChangeBackSlash_to_Slash(option);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--strength");
		(void)sprintf(option, "%lf", data->strength);
		(void)AddArgument(arguments, option);

		break;
	default:
		return;
	}

end:

	AddStableDiffusionExtentionCommand(&data->extention, arguments, option);
}

typedef struct _STABLE_DIFFUSION_HISTORY_DATA
{
	int32 num_layers;
	int32 previous_layer_name_length;
} STABLE_DIFFUSION_HISTORY_DATA;

void AddStableDiffusionHistory(
	DRAW_WINDOW* canvas,
	STABLE_DIFFUSION_PLUGIN_DATA* stable_diffusion,
	LAYER* previous_layer,
	LAYER** new_layers,
	uint8** png_datas,
	size_t* png_data_lengths,
	int num_layers,
	const char* plug_in_name
)
{
	MEMORY_STREAM *write_stream = CreateMemoryStream(4096);
	STABLE_DIFFUSION_HISTORY_DATA history_data = {0};
	int i;

	history_data.num_layers = num_layers;
	history_data.previous_layer_name_length = (int32)strlen(previous_layer->name) + 1;
	(void)MemWrite(&history_data, sizeof(history_data), 1, write_stream);

	(void)MemWrite(previous_layer->name, 1, history_data.previous_layer_name_length, write_stream);
	for(i=0; i<num_layers; i++)
	{
		int32 name_length = (int)strlen(new_layers[i]->name) + 1;
		(void)MemWrite(&name_length, sizeof(name_length), 1, write_stream);
	}

	for(i=0; i<num_layers; i++)
	{
		(void)MemWrite(new_layers[i]->name, 1, strlen(new_layers[i]->name)+1, write_stream);
	}

	for(i=0; i<num_layers; i++)
	{
		(void)MemWrite(&png_data_lengths[i], sizeof(size_t), 1, write_stream);
	}

	for(i=0; i<num_layers; i++)
	{
		(void)MemWrite(png_datas[i], 1, png_data_lengths[i], write_stream);
	}

	AddPlugInHistory(canvas, plug_in_name, write_stream->buff_ptr, write_stream->data_point);

	(void)DeleteMemoryStream(write_stream);
}

G_MODULE_EXPORT void Undo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	STABLE_DIFFUSION_HISTORY_DATA history_data;
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	LAYER *target;
	int32 layer_name_lengths[MAXIMUM_GENERATE];
	int i;

	(void)MemRead(&history_data, sizeof(history_data), 1, &stream);
	(void)MemSeek(&stream, history_data.previous_layer_name_length, SEEK_CUR);
	for(i=0; i<history_data.num_layers; i++)
	{
		(void)MemRead(&layer_name_lengths[i], sizeof(int32), 1, &stream);
	}
	for(i=0; i<history_data.num_layers; i++)
	{
		target = SearchLayer(canvas->layer, (char*)&stream.buff_ptr[stream.data_point]);
		if(target != NULL)
		{
			DeleteLayer(&target);
			canvas->num_layer--;
		}
		(void)MemSeek(&stream, layer_name_lengths[i], SEEK_CUR);
	}
}

G_MODULE_EXPORT void Redo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	STABLE_DIFFUSION_HISTORY_DATA history_data;
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	LAYER **recover_layers;
	LAYER *previous_layer;
	char *previous_layer_name;
	int32 layer_name_lengths[MAXIMUM_GENERATE];
	int32 png_data_lengths[MAXIMUM_GENERATE];
	int i;

	(void)MemRead(&history_data, sizeof(history_data), 1, &stream);
	previous_layer_name = (char*)&stream.buff_ptr[stream.data_point];
	previous_layer = SearchLayer(canvas->layer, previous_layer_name);
	if(previous_layer == NULL)
	{
		return;
	}
	recover_layers = (LAYER**)malloc(sizeof(*recover_layers) * history_data.num_layers);
	(void)MemSeek(&stream, history_data.previous_layer_name_length, SEEK_CUR);
	for(i=0; i<history_data.num_layers; i++)
	{
		(void)MemRead(&layer_name_lengths[i], sizeof(int32), 1, &stream);
	}
	for(i=0; i<history_data.num_layers; i++)
	{
		recover_layers[i] = CreateLayer(0, 0, canvas->width, canvas->height, 4, TYPE_NORMAL_LAYER,
			previous_layer, previous_layer->next, (char*)&stream.buff_ptr[stream.data_point], canvas);
		(void)MemSeek(&stream, layer_name_lengths[i], SEEK_CUR);
	}
	for(i=0; i<history_data.num_layers; i++)
	{
		(void)MemRead(&png_data_lengths[i], sizeof(int32), 1, &stream);
	}
	for(i=0; i<history_data.num_layers; i++)
	{
		uint8 *pixels;
		int32 width, height, stride;
		MEMORY_STREAM png_stream = {&stream.buff_ptr[stream.data_point], 0, png_data_lengths[i], 1};
		pixels = ReadPNGStream(&stream, (stream_func_t)MemRead,
			&width, &height, &stride);
		ScaleImage(pixels, width, height, GetLayerPixels(recover_layers[i]),
			GetLayerWidth(recover_layers[i]), GetLayerHeight(recover_layers[i]), (FLOAT_T)GetLayerWidth(recover_layers[i]) / width);
		MemoryFree(pixels);
		(void)MemSeek(&stream, png_data_lengths[i], SEEK_CUR);
		previous_layer = recover_layers[i];
	}

	for(i=0; i<history_data.num_layers; i++)
	{
		canvas->num_layer++;
		LayerViewAddLayer(recover_layers[i], canvas->layer, canvas->app->layer_window.view, canvas->num_layer);
	}

	canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_UNDER;
}

void StableDiffusionReadInitializeFile(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	const char* file_path,
	int* window_width,
	int* window_height
)
{
	FILE *fp = fopen(file_path, "rb");
	INI_FILE *ini;
	char *text;
	size_t file_size;
	char *file_data;
	int value;

	if(fp == NULL)
	{
		return;
	}

	(void)fseek(fp, 0, SEEK_END);
	file_size = ftell(fp);
	if(file_size == 0)
	{
		(void)fclose(fp);
		return;
	}
	file_data = (char*)malloc(file_size);
	rewind(fp);
	(void)fread(file_data, 1, file_size, fp);
	rewind(fp);
	ini = CreateIniFile(fp, fread, file_size, INI_READ);

	text = IniFileStrdup(ini, "SETTING", "DEVICE");
	if(text != NULL)
	{
		if(StringCompareIgnoreCase(text, "CUDA") == 0)
		{
			data->device = STABLE_DIFFUSION_DEVICE_CUDA;
		}
		else if(StringCompareIgnoreCase(text, "CPU") == 0)
		{
			data->device = STABLE_DIFFUSION_DEVICE_CPU;
		}
		else if(StringCompareIgnoreCase(text, "DirectML") == 0)
		{
			data->device = STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING;
		}
		MemoryFree(text);
	}

	data->num_generate = IniFileGetInteger(ini, "SETTING", "NUM_GENERATE");
	data->num_steps = IniFileGetInteger(ini, "SETTING", "NUM_STEPS");
	data->image_size = IniFileGetInteger(ini, "SETTING", "IMAGE_SIZE");
	data->model_file_path = IniFileStrdup(ini, "SETTING", "MODEL_FILE_PATH");
	data->seed = IniFileGetInteger(ini, "SETTING", "SEED");
	data->strength = IniFileGetDouble(ini, "SETTING", "STRENGTH") * 0.01;
	data->safety_check = IniFileGetInteger(ini, "SETTING", "SAFETY_CHECK");
	data->cfg_scale = IniFileGetDouble(ini, "SETTING", "CFG_SCALE");
	data->clip_skip = IniFileGetInteger(ini, "SETTING", "CLIP_SKIP");
	value = IniFileGetInteger(ini, "SETTING", "WINDOW_WIDTH");
	if(value > 0)
	{
		*window_width = value;
	}
	value = IniFileGetInteger(ini, "SETTING", "WINDOW_HEIGHT");
	if(value > 0)
	{
		*window_height = value;
	}

	ini->delete_func(ini);

	(void)fclose(fp);
	free(file_data);
}

void StableDiffusionWriteInitializeFile(
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	const char* file_path,
	int window_width,
	int window_height
)
{
	FILE *fp = fopen(file_path, "wb");
	INI_FILE *ini;

	if(fp == NULL)
	{
		return;
	}

	ini = CreateIniFile(fp, NULL, 0, INI_WRITE);

	switch(data->device)
	{
	case STABLE_DIFFUSION_DEVICE_CUDA:
		(void)IniFileAddString(ini, "SETTING", "DEVICE", "CUDA");
		break;
	case STABLE_DIFFUSION_DEVICE_CPU:
		(void)IniFileAddString(ini, "SETTING", "DEVICE", "CPU");
		break;
	case STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING:
		(void)IniFileAddString(ini, "SETTING", "DEVICE", "DirectML");
		break;
	}

	(void)IniFileAddInteger(ini, "SETTING", "NUM_GENERATE", data->num_generate, 10);
	(void)IniFileAddInteger(ini, "SETTING", "NUM_STEPS", data->num_steps, 10);
	(void)IniFileAddInteger(ini, "SETTING", "IMAGE_SIZE", data->image_size, 10);
	(void)IniFileAddString(ini, "SETTING", "MODEL_FILE_PATH", data->model_file_path);
	(void)IniFileAddInteger(ini, "SETTING", "SEED", data->seed, 10);
	(void)IniFileAddDouble(ini, "SETTING", "STRENGTH", data->strength * 100, 3);
	(void)IniFileAddInteger(ini, "SETTING", "SAFETY_CHECK", data->safety_check, 10);
	(void)IniFileAddDouble(ini, "SETTING", "CFG_SCALE", data->cfg_scale, 4);
	(void)IniFileAddInteger(ini, "SETTING", "CLIP_SKIP", data->clip_skip, 10);
	if(window_width > 0)
	{
		(void)IniFileAddInteger(ini, "SETTING", "WINDOW_WIDTH", window_width, 10);
	}
	(void)IniFileAddInteger(ini, "SETTING", "SAFETY_CHECK", data->safety_check, 10);
	if(window_height > 0)
	{
		(void)IniFileAddInteger(ini, "SETTING", "WINDOW_HEIGHT", window_height, 10);
	}

	(void)WriteIniFile(ini, fwrite);

	ini->delete_func(ini);

	(void)fclose(fp);
}

#ifdef __cplusplus
}
#endif
