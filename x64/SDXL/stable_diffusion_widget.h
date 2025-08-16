#ifndef _INCLUDED_STABLE_DIFFUSION_WIDGET_H_
#define _INCLUDED_STABLE_DIFFUSION_WIDGET_H_

#include "stable_diffusion.h"
#include "upscale_widget.h"
#include "extention_widget.h"
#include "lora_training_widget.h"

typedef struct _STABLE_DIFFUSION_PLUGIN_WIDGET_LABELS
{
	char *schedulers[NUM_STABLE_DIFFUSION_SCHEDULER_TYPE];
} STABLE_DIFFUSION_PLUGIN_WIDGET_LABELS;

typedef enum _eSTABLE_DIFFUSION_PLUGIN_TAB_ID
{
	STABLE_DIFFUSION_PLUGIN_TAB_ID_MAIN,
	STABLE_DIFFUSION_PLUGIN_TAB_ID_EXTENTIONS,
	STABLE_DIFFUSION_PLUGIN_TAB_ID_LORA,
	STABLE_DIFFUSION_PLUGIN_TAB_ID_LINE_ART
} eSTABLE_DIFFUSION_PLUGIN_TAB_ID;

typedef struct _STABLE_DIFFUSION_PLUGIN_WIDGET
{
	STABLE_DIFFUSION_PLUGIN_DATA *data;
	STABLE_DIFFUSION_PLUGIN_WIDGET_LABELS labels;
	STABLE_DIFFUSION_EXTENTION_WIDGET extention;
	UPSCALE_WIDGETS upscale;
	LORA_TRAINING_WIDGET lora_training;
	WATCH_STD_OUT log_watcher;
	GtkWidget *prompt_text_view;
	GtkWidget *negative_prompt_text_view;
	GtkWidget *check_point_file_chooser;
	GtkWidget *generate_button;
	GtkWidget *scheduler_selector;
	GtkWidget *input_image_view;
	GtkWidget *output_image_view;
	GtkWidget *previous_button, *next_button;
	GtkWidget *genrate_type_radio_buttons[3];
	GtkWidget *input_image_frame;
	GtkWidget *input_image_radio_buttons[2];
	GtkWidget *input_layer_select;
	GtkWidget *stdout_viewer;
	GtkAdjustment *size_adjustment;
	GtkAdjustment *num_generate_adjustment;
	GtkAdjustment *num_steps_adjustment;
	GtkAdjustment *cfg_scale_adjustment;
	GtkAdjustment *clip_skip_adjustment;
	GtkAdjustment *strength_adjustment;
	GtkWidget *seed_spin_button;
	GtkWidget *num_generate_spin_button;
	eSTABLE_DIFFUSION_INPUT_PIXELS_SOURCE input_source;
	int num_output_images;
	int current_tab_id;
	uint8 **pixels;
	int output_image_width,	output_image_height;
	int current_image;
	int generated;
	int num_generated;
	uint8 **generated_png_data;
	size_t *png_data_lengths;
} STABLE_DIFFUSION_PLUGIN_WIDGET;

#endif	/* #ifndef _INCLUDED_STABLE_DIFFUSION_WIDGET_H_ */
