#ifndef _INCLUDED_LORA_TRAINING_WIDGET_H_
#define _INCLUDED_LORA_TRAINING_WIDGET_H_

#include "lora_training.h"

typedef struct _LORA_TRAINING_WIDGET
{
	LORA_TRAINING *training;
	GtkWidget *class_token_editor;
	GtkWidget *start_button;
	GtkWidget *stdout_viewer;
	WATCH_STD_OUT log_watcher;
	char *toml_file_path;
	void *main_data;
	void *main_widget;
} LORA_TRAINING_WIDGET;

#ifdef __cplusplus
extern "C" {
#endif

extern void InitializeLoaraTrainingWidget(
	LORA_TRAINING_WIDGET* widget_data,
	LORA_TRAINING* training,
	void* main_data,
	void* main_widget
);

extern GtkWidget* MakeLoraTrainingWidget(LORA_TRAINING_WIDGET* widget_data);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_LORA_TRAINING_WIDGET_H_ */
