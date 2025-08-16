#ifndef _INCLUDED_LORA_TRAINING_H_
#define _INCLUDED_LORA_TRAINING_H_

#include "utils.h"
#include "extention.h"

typedef struct _LORA_TRAINING
{
	TAGGER_SETTING tagger_setting;
	char *image_data_directory;
	char *base_model_path;
	char *output_file_path;
	FLOAT_T prior_weight;
	int max_train_steps;
	FLOAT_T learning_rate;
	int save_every_n_epochs;
	int network_dimension;
	int use_xformers;
	int cache_latents;
	int gradient_checkpointing;
	int enable_bucket;
	int resolution;
	int batch_size;
	char *class_token;
	int num_repeats;
} LORA_TRAINING;

#ifdef __cplusplus
extern "C" {
#endif

extern void InitializeLoraTraining(LORA_TRAINING* lora_training);

extern int WriteTomlFile(
	LORA_TRAINING* lora_training,
	const char* path
);

extern int GetLoraTrainingCommand(
	LORA_TRAINING* lora_training,
	const char* python_path,
	const char* script_path,
	const char* toml_file_path,
	ARGUMENTS* arguments,
	ENVIRONMENTS* environments
);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_LORA_TRAINING_H_ */