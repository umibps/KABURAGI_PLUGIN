// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <string.h>
#include "lora_training.h"
#include "extention.h"

#ifdef __cplusplus
extern "C" {
#endif

void InitializeLoraTraining(LORA_TRAINING* lora_training)
{
#define DEFAULT_RESOLUTION (512)
#define DEFAULT_PRIOR_WEIGHT (1.0)
#define DEFAULT_MAX_TRAIN_STEPS (400)
#define DEFAULT_LERINING_RATE (1.0e-4)
#define DEFAULT_SAVE_EVERY_N_EPOCHS (1)
#define DEFAULT_BATCH_SIZE (4)
#define DEFAULT_NUM_REPEATS (10)

	(void)memset(lora_training, 0, sizeof(*lora_training));

	lora_training->prior_weight = DEFAULT_PRIOR_WEIGHT;
	lora_training->resolution = DEFAULT_RESOLUTION;
	lora_training->max_train_steps = DEFAULT_MAX_TRAIN_STEPS;
	lora_training->learning_rate = DEFAULT_LERINING_RATE;
	lora_training->save_every_n_epochs = DEFAULT_SAVE_EVERY_N_EPOCHS;
	lora_training->use_xformers = TRUE;
	lora_training->cache_latents = TRUE;
	lora_training->gradient_checkpointing = TRUE;
	lora_training->batch_size = DEFAULT_BATCH_SIZE;
	lora_training->enable_bucket = TRUE;
	lora_training->num_repeats = DEFAULT_NUM_REPEATS;

	lora_training->tagger_setting.threshold = TAGGER_DEFAULT_THRESHOLD;
}

int WriteTomlFile(
	LORA_TRAINING* lora_training,
	const char* path
)
{
	FILE *fp;

	if((fp = fopen(path, "w")) == NULL)
	{
		return FALSE;
	}

	(void)fprintf(fp, "[general]\n");
	(void)fprintf(fp, "enable_bucket = %s\n\n", lora_training->enable_bucket ? "true" : "false");

	(void)fprintf(fp, "[[datasets]]\n");
	(void)fprintf(fp, "resolution = %d\n", lora_training->resolution);
	(void)fprintf(fp, "batch_size = %d\n\n", lora_training->batch_size);

	(void)fprintf(fp, "  [[datasets.subsets]]\n");
	(void)fprintf(fp, "  image_dir = \'%s\'\n", lora_training->image_data_directory);
	(void)fprintf(fp, "  class_tokens = \'%s\'\n", lora_training->class_token);
	(void)fprintf(fp, "  num_repeats = %d\n", lora_training->num_repeats);
	(void)fprintf(fp, "  caption_extension = \'.txt\'");

	(void)fclose(fp);

	return TRUE;
}

int GetLoraTrainingCommand(
	LORA_TRAINING* lora_training,
	const char* python_path,
	const char* script_path,
	const char* toml_file_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
)
{
	char option[4096];
	char *path;
	char *out_directory_path;
	char *file_name;
	char *extention = NULL;
	char *pointer, *target;

	InitializeArguments(arguments);
	InitializePythonEnvironments(environments, python_path, script_path);

	(void)sprintf(option, "%s/python.exe", python_path);
	(void)AddArgument(arguments, option);

	(void)sprintf(option, "%s/KohyaSS/train_lora.py", script_path);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--pretrained_model_name_or_path");
	(void)AddArgument(arguments, lora_training->base_model_path);

	(void)AddArgument(arguments, "--dataset_config");
	(void)AddArgument(arguments, toml_file_path);

	path = strdup(lora_training->output_file_path);
	out_directory_path = strdup(path);
	target = NULL;
	pointer = file_name = out_directory_path;
	while(*pointer != '\0')
	{
		if(*pointer == '/' || *pointer == '\\')
		{
			file_name = pointer + 1;
			target = pointer;
		}
		pointer++;
	}
	if(target != NULL)
	{
		*target = '\0';
	}
	(void)AddArgument(arguments, "--output_dir");
	(void)AddArgument(arguments, out_directory_path);
	(void)AddArgument(arguments, "--output_name");
	(void)AddArgument(arguments, file_name);

	pointer = file_name;
	while(*pointer != '\0')
	{
		if(*pointer == '.')
		{
			extention = pointer + 1;
		}
		pointer++;
	}
	(void)AddArgument(arguments, "--save_model_as");
	if(extention == NULL || StringCompareIgnoreCase(extention, "safetensors") == 0)
	{
		(void)AddArgument(arguments, "safetensors");
	}
	else if(StringCompareIgnoreCase(extention, "pt") == 0)
	{
		(void)AddArgument(arguments, "pt");
	}
	else
	{
		(void)AddArgument(arguments, "ckpt");
	}

	(void)AddArgument(arguments, "--prior_loss_weight");
	(void)sprintf(option, "%lf", lora_training->prior_weight);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--max_train_steps");
	(void)sprintf(option, "%d", lora_training->max_train_steps);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--learning_rate");
	(void)sprintf(option, "%7.4e", lora_training->learning_rate);
	(void)AddArgument(arguments, option);

	(void)AddArgument(arguments, "--optimizer_type");
	(void)AddArgument(arguments, "AdamW8bit");

	(void)AddArgument(arguments, "--mixed_precision");
	(void)AddArgument(arguments, "fp16");

	(void)AddArgument(arguments, "--network_module");
	(void)AddArgument(arguments, "networks.lora");

	if(lora_training->use_xformers)
	{
		(void)AddArgument(arguments, "--xformers");
	}

	if(lora_training->cache_latents)
	{
		(void)AddArgument(arguments, "--cache_latents");
	}

	if(lora_training->gradient_checkpointing)
	{
		(void)AddArgument(arguments, "--gradient_checkpointing");
	}

	(void)AddArgument(arguments, "--save_every_n_epochs");
	(void)sprintf(option, "%d", lora_training->save_every_n_epochs);
	(void)AddArgument(arguments, option);

	free(out_directory_path);
	free(path);

	return TRUE;
}

#ifdef __cplusplus
}
#endif
