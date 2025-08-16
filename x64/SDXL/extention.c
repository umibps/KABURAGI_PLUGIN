// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif


#include <string.h>
#include <zlib.h>
#include "extention.h"
#include "utils.h"
#include "../../image_read_write.h"

#ifdef __cplusplus
extern "C" {
#endif

void InitializeStableDiffusionExtention(
	STABLE_DIFFUSION_EXTENTION* extention_data,
	const char* python_path,
	const char* control_net_model_directory,
	const char* vae_model_directory,
	const char* input_directory,
	void* active_layer
)
{
	(void)memset(extention_data, 0, sizeof(*extention_data));

	extention_data->python_path = strdup(python_path);
	if(control_net_model_directory != NULL)
	{
		extention_data->control_net_setting.model_directory_path = strdup(control_net_model_directory);
	}
	if(vae_model_directory != NULL)
	{
		extention_data->vae_setting.model_directory_path = strdup(vae_model_directory);
	}
	if(input_directory != NULL)
	{
		extention_data->input_directory = strdup(input_directory);
	}
	extention_data->control_net_setting.canny_setting.lower_threshold = CANNY_DEFAULT_LOWER_THRESHOLD;
	extention_data->control_net_setting.canny_setting.higher_threshold = CANNY_DEFAULT_HIGHER_THRESHOLD;
	extention_data->control_net_setting.source_layer = active_layer;

	extention_data->tagger_setting.source_layer = active_layer;
	extention_data->tagger_setting.threshold = TAGGER_DEFAULT_THRESHOLD;
}

void ReleaseStableDiffsionExtention(STABLE_DIFFUSION_EXTENTION* extention_data)
{
	free(extention_data->python_path);
	free(extention_data->control_net_setting.input_pixel_data);
	free(extention_data->vae_setting.model_directory_path);
}

void AddStableDiffusionExtentionCommand(
	STABLE_DIFFUSION_EXTENTION* extention_data,
	ARGUMENTS* arguments,
	char* option_buffer
)
{
	FILE *fp;
	char path[4096];
	char conditioning_str[1024], *conditioning_str_p;
	char *extention;
	char *pointer;
	const char *controlnet_model_paths[128];
	int num_controlnet_image = 0;
	int i;

	conditioning_str_p = conditioning_str;

	if(extention_data->control_net_setting.canny_setting.enabled
		&& extention_data->control_net_setting.canny_setting.model_file_path != NULL)
	{
		(void)sprintf(path, "%s/control_net_image.png", extention_data->input_directory);
		fp = fopen(path, "wb");
		if(fp != NULL)
		{
			WritePNGStream(fp, fwrite, fflush, extention_data->control_net_setting.input_pixel_data,
					extention_data->control_net_setting.image_width, extention_data->control_net_setting.image_height,
						extention_data->control_net_setting.image_width * 4, 4, 0, Z_DEFAULT_COMPRESSION);
			(void)fclose(fp);
			(void)AddArgument(arguments, "--canny-model-file-path");
			(void)AddArgument(arguments, extention_data->control_net_setting.canny_setting.model_file_path);
			(void)AddArgument(arguments, "--canny-lower-threshold");
			(void)sprintf(option_buffer, "%d", extention_data->control_net_setting.canny_setting.lower_threshold);
			(void)AddArgument(arguments, option_buffer);
			(void)AddArgument(arguments, "--canny-higher-threshold");
			(void)sprintf(option_buffer, "%d", extention_data->control_net_setting.canny_setting.higher_threshold);
			(void)AddArgument(arguments, option_buffer);
			(void)AddArgument(arguments, "--canny-image-file-path");
			(void)AddArgument(arguments, path);
			(void)AddArgument(arguments, "--canny-weight");
			(void)sprintf(conditioning_str, "%.2lf", extention_data->control_net_setting.canny_setting.conditioning_scale);
			(void)AddArgument(arguments, conditioning_str);
			
		}
	}

	if(extention_data->control_net_setting.openpose_setting.enabled
		&& extention_data->control_net_setting.openpose_setting.model_file_path != NULL)
	{
		controlnet_model_paths[num_controlnet_image]
			= extention_data->control_net_setting.openpose_setting.model_file_path;
		conditioning_str_p += sprintf(conditioning_str_p, "%.2lf ",
			extention_data->control_net_setting.openpose_setting.conditioning_scale);
		num_controlnet_image++;
	}

	if(extention_data->control_net_setting.any_test_setting.enabled
		&& extention_data->control_net_setting.any_test_setting.model_file_path != NULL)
	{
		controlnet_model_paths[num_controlnet_image]
			= extention_data->control_net_setting.any_test_setting.model_file_path;
		conditioning_str_p += sprintf(conditioning_str_p, "%.2lf ",
			extention_data->control_net_setting.any_test_setting.conditioning_scale);
		num_controlnet_image++;
	}

	if(conditioning_str_p > conditioning_str + 1)
	{
		conditioning_str[strlen(conditioning_str)] = '\0';
		(void)AddArgument(arguments, "--controlnet-conditioning-scale");
		(void)AddArgument(arguments, conditioning_str);
	}

	if(num_controlnet_image > 0)
	{
		(void)sprintf(path, "%s/control_net.png", extention_data->control_net_setting.model_directory_path);
		fp = fopen(path, "wb");
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
		{
			int i;
			for(i=0; i<extention_data->control_net_setting.image_width * extention_data->control_net_setting.image_height; i++)
			{
				unsigned char swap = extention_data->control_net_setting.input_pixel_data[i*4];
				extention_data->control_net_setting.input_pixel_data[i*4]
					= extention_data->control_net_setting.input_pixel_data[i*4+2];
				extention_data->control_net_setting.input_pixel_data[i*4+2] = swap;
			}
		}
#endif
		WritePNGStream(fp, fwrite, fflush, extention_data->control_net_setting.input_pixel_data,
			extention_data->control_net_setting.image_width, extention_data->control_net_setting.image_height,
				extention_data->control_net_setting.image_width * 4, 4, 0, Z_DEFAULT_COMPRESSION);
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
		{
			int i;
			for(i=0; i<extention_data->control_net_setting.image_width * extention_data->control_net_setting.image_height; i++)
			{
				unsigned char swap = extention_data->control_net_setting.input_pixel_data[i*4];
				extention_data->control_net_setting.input_pixel_data[i*4]
					= extention_data->control_net_setting.input_pixel_data[i*4+2];
				extention_data->control_net_setting.input_pixel_data[i*4+2] = swap;
			}
		}
#endif
		(void)fclose(fp);
		(void)AddArgument(arguments, "--control-net-source-image-file-path");
		for(i=0; i<num_controlnet_image; i++)
		{
			(void)AddArgument(arguments, path);
		}

		(void)AddArgument(arguments, "--controlnet-model-file-path");
		for(i=0; i<num_controlnet_image; i++)
		{
			AddArgument(arguments, controlnet_model_paths[i]);
		}
	}

	if(extention_data->easy_negative_setting.enabled
		&& extention_data->easy_negative_setting.model_file_path != NULL)
	{
		(void)AddArgument(arguments, "--easy-negative-model-file-path");
		(void)AddArgument(arguments, extention_data->easy_negative_setting.model_file_path);
	}

	if(extention_data->vae_setting.enabled
		&& extention_data->vae_setting.model_file_path != NULL)
	{
		int find_config = FALSE;

		(void)AddArgument(arguments, "--vae-file-path");
		(void)AddArgument(arguments, extention_data->vae_setting.model_file_path);

		(void)strcpy(path, extention_data->vae_setting.model_file_path);
		extention = NULL;
		pointer = path;
		while(*pointer != '\0')
		{
			if(*pointer == '.')
			{
				extention = pointer + 1;
			}
			pointer++;
		}
		if(extention != NULL)
		{
			(void)strcpy(extention, "yaml");
			if((fp = fopen(path, "r")) != NULL)
			{
				(void)AddArgument(arguments, "--vae-convert-config-file");
				(void)AddArgument(arguments, path);
				(void)fclose(fp);
				find_config = TRUE;
			}
		}
		if(find_config == FALSE)
		{
			(void)sprintf(path, "%s/Scripts/v1-inference.yaml", extention_data->python_path);
			(void)AddArgument(arguments, "--vae-convert-config-file");
			(void)AddArgument(arguments, path);
		}

		(void)AddArgument(arguments, "--vae-modeldir");
		(void)AddArgument(arguments, extention_data->vae_setting.model_directory_path);
	}

	if(extention_data->lora_setting.enabled
		&& extention_data->lora_setting.model_file_path != NULL)
	{
		(void)AddArgument(arguments, "--lora-model-file-path");
		(void)AddArgument(arguments, extention_data->lora_setting.model_file_path);
	}
}

void GetTaggerCommand(
	STABLE_DIFFUSION_EXTENTION* extention,
	const char* python_path,
	const char* script_path,
	const char* image_file_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
)
{
	FILE *fp;
	char option[4096];

	InitializeArguments(arguments);
	InitializePythonEnvironments(environments, python_path, script_path);

	fp = fopen(image_file_path, "wb");
	if(extention->tagger_setting.image_pixels == NULL || fp == NULL)
	{
		if(fp != NULL)
		{
			(void)fclose(fp);
		}
		return;
	}

	(void)sprintf(option, "%s/python.exe", python_path);
	(void)AddArgument(arguments, option);

#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
	{
		int i;
		for(i=0; i<extention->tagger_setting.image_width * extention->tagger_setting.image_height; i++)
		{
			unsigned char swap = extention->tagger_setting.image_pixels[i*4];
			extention->tagger_setting.image_pixels[i*4]
				= extention->tagger_setting.image_pixels[i*4+2];
			extention->tagger_setting.image_pixels[i*4+2] = swap;
		}
	}
#endif
	WritePNGStream(fp, fwrite, fflush, extention->tagger_setting.image_pixels,
		extention->tagger_setting.image_width, extention->tagger_setting.image_height,
			extention->tagger_setting.image_width * 4, 4, 0, Z_DEFAULT_COMPRESSION);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
	{
		int i;
		for(i=0; i<extention->tagger_setting.image_width * extention->tagger_setting.image_height; i++)
		{
			unsigned char swap = extention->tagger_setting.image_pixels[i*4];
			extention->tagger_setting.image_pixels[i*4]
				= extention->tagger_setting.image_pixels[i*4+2];
			extention->tagger_setting.image_pixels[i*4+2] = swap;
		}
	}
#endif

	switch(extention->tagger_setting.type)
	{
	case TAGGER_TYPE_DEEP_DANBOORU:
	
		(void)sprintf(option, "%s/deepdanbooru/evaluate.py", script_path);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--target-paths");
		(void)AddArgument(arguments, image_file_path);

		(void)AddArgument(arguments, "--threshold");
		(void)sprintf(option, "%lf", extention->tagger_setting.threshold);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--project-path");
		(void)sprintf(option, "%s/deepdanbooru/assets", script_path);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--allow-gpu");

		break;
	case TAGGER_TYPE_WD:
		(void)sprintf(option, "%s/wa_tagger.py", script_path);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--model-path");
		(void)sprintf(option, "%s/tagger", script_path);

		(void)AddArgument(arguments, "--input-image-path");
		
		break;
	}

	(void)fclose(fp);
}

void GetCaptioningTaggerCommand(
	TAGGER_SETTING* setting,
	const char* python_path,
	const char* script_path,
	const char* image_directory_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
)
{
	char option[4096];

	InitializeArguments(arguments);
	InitializePythonEnvironments(environments, python_path, script_path);

	(void)sprintf(option, "%s/python.exe", python_path);
	(void)AddArgument(arguments, option);

	(void)sprintf(option, "%s/deepdanbooru/evaluate.py", script_path);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--target-paths");
	(void)AddArgument(arguments, image_directory_path);

	(void)AddArgument(arguments, "--threshold");
	(void)sprintf(option, "%lf", setting->threshold);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--project-path");
	(void)sprintf(option, "%s/deepdanbooru/assets", script_path);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--allow-gpu");

	(void)AddArgument(arguments, "--allow-directory");

	(void)AddArgument(arguments, "--save-txt");
}

static void ReadCannyInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	char path[4096 * 4];
	data->control_net_setting.canny_setting.enabled = IniFileGetInteger(ini, "CONTROL_NET", "CANNY_ENABLED");
	(void)IniFileGetString(ini, "CONTROL_NET", "CANNY_MODEL_FILE_PATH", path, sizeof(path));
	data->control_net_setting.canny_setting.model_file_path = strdup(path);
	data->control_net_setting.canny_setting.lower_threshold = IniFileGetInteger(ini, "CONTROL_NET", "CANNY_LOWER_THRESHOLD");
	data->control_net_setting.canny_setting.higher_threshold = IniFileGetInteger(ini, "CONTROL_NET", "CANNY_HIGHER_THRESHOLD"); 
	data->control_net_setting.canny_setting.conditioning_scale =
		IniFileGetDouble(ini, "CONTROL_NET", "CANNY_CONDITIONING_SCALE");
}

static void WriteCannyInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	(void)IniFileAddInteger(ini, "CONTROL_NET", "CANNY_ENABLED", data->control_net_setting.canny_setting.enabled, 10);
	(void)IniFileAddString(ini, "CONTROL_NET", "CANNY_MODEL_FILE_PATH", data->control_net_setting.canny_setting.model_file_path);
	(void)IniFileAddInteger(ini, "CONTROL_NET", "CANNY_LOWER_THRESHOLD", data->control_net_setting.canny_setting.lower_threshold, 10);
	(void)IniFileAddInteger(ini, "CONTROL_NET", "CANNY_HIGHER_THRESHOLD", data->control_net_setting.canny_setting.higher_threshold, 10);
	(void)IniFileAddDouble(ini, "CONTROL_NET", "CANNY_CONDITIONING_SCALE", data->control_net_setting.canny_setting.conditioning_scale, 2);
}

static void ReadOpenPoseInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	char path[4096 * 4];
	data->control_net_setting.openpose_setting.enabled = IniFileGetInteger(ini, "CONTROL_NET", "OPEN_POSE_ENABLED");
	(void)IniFileGetString(ini, "CONTROL_NET", "OPEN_POSE_MODEL_FILE_PATH", path, sizeof(path));
	data->control_net_setting.openpose_setting.model_file_path = strdup(path);
	data->control_net_setting.openpose_setting.conditioning_scale =
		IniFileGetDouble(ini, "CONTROL_NET", "OPEN_POSE_CONDITIONING_SCALE");
}

static void WriteOpenPoseInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	(void)IniFileAddInteger(ini, "CONTROL_NET", "OPEN_POSE_ENABLED", data->control_net_setting.openpose_setting.enabled, 10);
	(void)IniFileAddString(ini, "CONTROL_NET", "OPEN_POSE_MODEL_FILE_PATH", data->control_net_setting.openpose_setting.model_file_path);
	(void)IniFileAddDouble(ini, "CONTROL_NET", "OPEN_POSE_CONDITIONING_SCALE", data->control_net_setting.openpose_setting.conditioning_scale, 2);
}

static void ReadAnyTestInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	char path[4096 * 4];
	data->control_net_setting.any_test_setting.enabled = IniFileGetInteger(ini, "CONTROL_NET", "ANY_TEST_ENABLED");
	(void)IniFileGetString(ini, "CONTROL_NET", "ANY_TEST_MODEL_FILE_PATH", path, sizeof(path));
	data->control_net_setting.any_test_setting.model_file_path = strdup(path);
	data->control_net_setting.any_test_setting.conditioning_scale =
		IniFileGetDouble(ini, "CONTROL_NET", "ANY_TEST_CONDITIONING_SCALE");
}

static void WriteAnyTestInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	(void)IniFileAddInteger(ini, "CONTROL_NET", "ANY_TEST_ENABLED", data->control_net_setting.any_test_setting.enabled, 10);
	(void)IniFileAddString(ini, "CONTROL_NET", "ANY_TEST_MODEL_FILE_PATH", data->control_net_setting.any_test_setting.model_file_path);
	(void)IniFileAddDouble(ini, "CONTROL_NET", "ANY_TEST_CONDITIONING_SCALE", data->control_net_setting.any_test_setting.conditioning_scale, 2);
}

static void ReadControlNetInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	ReadCannyInitializeFile(data, ini);
	ReadOpenPoseInitializeFile(data, ini);
	ReadAnyTestInitializeFile(data, ini);
}

static void WriteControlNetInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	WriteCannyInitializeFile(data, ini);
	WriteOpenPoseInitializeFile(data, ini);
	WriteAnyTestInitializeFile(data, ini);
}

static void ReadEasyNegativeInitialzeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	data->easy_negative_setting.enabled = IniFileGetInteger  (ini, "CONTROL_NET", "EASY_NEGATIVE_ENABLED");
	data->easy_negative_setting.model_file_path = IniFileStrdup(ini, "CONTROL_NET", "EASY_NAGATIVE_MODEL_FILE_PATH");
}

static void WriteEasyNegativeInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	IniFileAddInteger(ini, "CONTROL_NET", "EASY_NEGATIVE_ENABLED", data->easy_negative_setting.enabled, 10);
	IniFileAddString(ini, "CONTROL_NET", "EASY_NAGATIVE_MODEL_FILE_PATH", data->easy_negative_setting.model_file_path);
}

static void ReadTaggerInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	data->tagger_setting.threshold = IniFileGetInteger(ini, "CONTROL_NET", "TAGGER_THRESHOLD");
}

static void WriteTaggerInitializeFile(STABLE_DIFFUSION_EXTENTION* data, INI_FILE* ini)
{
	(void)IniFileAddDouble(ini, "CONTROL_NET", "TAGGER_THRESHOLD", data->tagger_setting.threshold, 4);
}

void ReadStableDiffusionExtentionInitializeFile(STABLE_DIFFUSION_EXTENTION* data, const char* file_path)
{
	FILE *fp = fopen(file_path, "rb");
	INI_FILE *ini;
	size_t file_size;

	if(fp == NULL)
	{
		return;
	}

	(void)fseek(fp, 0, SEEK_END);
	file_size = ftell(fp);
	rewind(fp);
	ini = CreateIniFile(fp, fread, file_size, INI_READ);

	ReadCannyInitializeFile(data, ini);
	ReadEasyNegativeInitialzeFile(data, ini);
	ReadTaggerInitializeFile(data, ini);

	ini->delete_func(ini);
	(void)fclose(fp);
}

void WriteStableDiffusioniExtentionInitializeFile(STABLE_DIFFUSION_EXTENTION* data, const char* file_path)
{
	FILE *fp = fopen(file_path, "ab");
	INI_FILE *ini;

	if(fp == NULL)
	{
		return;
	}

	ini = CreateIniFile(fp, NULL, 0, INI_WRITE);

	WriteCannyInitializeFile(data, ini);
	WriteEasyNegativeInitializeFile(data, ini);
	WriteTaggerInitializeFile(data, ini);

	WriteIniFile(ini, fwrite);

	ini->delete_func(ini);
	(void)fclose(fp);
}

#ifdef __cplusplus
}
#endif
