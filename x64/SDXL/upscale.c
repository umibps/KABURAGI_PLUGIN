// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include "upscale.h"
#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

void GetUpscaleImagesCommand(
	eUPSCALE_TYPE type,
	const char* input_directory_path,
	const char* output_direcotry_path,
	const char* python_path,
	const char* scripts_path,
	int input_image_size,
	int output_image_size,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
)
{
	char option[4096];

	InitializeArguments(arguments);
	InitializePythonEnvironments(environments, python_path, scripts_path);

	(void)sprintf(option, "%s/python.exe", python_path);
	(void)AddArgument(arguments, option);

	switch(type)
	{
	case UPSCALE_TYPE_REAL_ESRGAN:
		(void)sprintf(option, "%s/Real-ESRGAN/inference_realesrgan.py", scripts_path);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "-n");

		if(output_image_size / input_image_size > 2)
		{
			(void)AddArgument(arguments, "RealESRGAN_x4plus");
		}
		else
		{
			(void)AddArgument(arguments, "RealESRGAN_x2plus");
		}

		(void)AddArgument(arguments, "-i");
		(void)sprintf(option, "%s", input_directory_path);
		(void)AddArgument(arguments, option);
		(void)AddArgument(arguments, "-o");
		(void)sprintf(option, "%s", output_direcotry_path);
		(void)AddArgument(arguments, option);
		break;
	case UPSCALE_TYPE_SWINIR:
		(void)sprintf(option, "\"%s/SwinIR/swinir_upscale.py\"", scripts_path);
		(void)AddArgument(arguments, option);

		(void)AddArgument(arguments, "--task real_sr");
		(void)AddArgument(arguments, "--large_model");

		if(output_image_size / input_image_size > 2)
		{
			(void)AddArgument(arguments, "--scale 4");
			(void)AddArgument(arguments, "--model_path");
			(void)sprintf(option, "%s/SwinIR/003_realSR_BSRGAN_DFO_s64w8_SwinIR-M_x4_GAN.pth", scripts_path);
			(void)AddArgument(arguments, option);
		}
		else
		{
			(void)AddArgument(arguments, "--scale 2");
			(void)AddArgument(arguments, "--model_path");
			(void)sprintf(option, "%s/SwinIR/003_realSR_BSRGAN_DFO_s64w8_SwinIR-M_x2_GAN.pth", scripts_path);
			(void)AddArgument(arguments, option);
		}

		(void)AddArgument(arguments, "-folder_lq");
		(void)sprintf(option, "%s", input_directory_path);
		(void)AddArgument(arguments, option);
		(void)AddArgument(arguments, "-save_dir");
		(void)sprintf(option, "%s", output_direcotry_path);
		(void)AddArgument(arguments, option);
	}
}

#ifdef __cplusplus
}
#endif
