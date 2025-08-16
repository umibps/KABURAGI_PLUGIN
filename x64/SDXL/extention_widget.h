#ifndef _INCLUDED_CONTROL_NET_WIDGET_H_
#define _INCLUDED_CONTROL_NET_WIDGET_H_

#include <gtk/gtk.h>
#include "extention.h"

#define TAGGER_KILL_TIME 60 * 3

typedef struct _STABLE_DIFFUSION_EXTENTION_WIDGET_LABEL
{
	int own_memory;
	char *enabled;
	char *there_is_no_any_setting;

	struct
	{
		char *control_net_mode;
		char *control_net_names[NUM_STABLE_DIFFUSION_CONTROL_NET];
		char *lower_threshold;
		char *higher_threshold;
	} control_net;

	struct
	{
		char *model_file_path;
	} easy_negative;
} STABLE_DIFFUSION_EXTENTION_WIDGET_LABEL;

typedef struct _STABLE_DIFFUSION_EXTENTION_WIDGET
{
	int initialized;
	STABLE_DIFFUSION_EXTENTION *setting_data;
	STABLE_DIFFUSION_EXTENTION_WIDGET_LABEL label_string;

	GtkWidget *control_net_setting_box;
	GtkWidget *control_net_setting;
	GtkWidget *control_net_source_image_chooser;
	GtkWidget *control_net_source_image_viewer;
	GtkWidget *control_net_layer_selector;

	GtkWidget *reference_image_chooser;
	GtkWidget *reference_image_viewer;
	GtkWidget *reference_layer_selector;

	GtkWidget *tagger_stdout;
	GtkWidget *tagger_result;
	GtkWidget *tagger_image_file_button;
	GtkWidget *tagger_execute_button;
	GtkWidget *tagger_layer_selector;
	GtkWidget *tagger_image_viewer;
	unsigned int tagger_kill_timer;
	clock_t tagger_before_time;
	char *tagger_image_file_path;
	WATCH_STD_OUT tagger_watcher;
	int num_tags;

	int control_net_input_type;
	int reference_input_type;
	int tagger_input_type;
	void *main_data;
	void *main_widget;
} STABLE_DIFFUSION_EXTENTION_WIDGET;

typedef struct _STABLE_DIFFUSION_LINE_ART_WIDGET
{
	STABLE_DIFFUSION_LINE_ART *setting_data;

	GtkWidget *prompt_editor;
	GtkWidget *negative_prompt_editor;
	GtkWidget *generate_button;
	GtkWidget *layer_selector;
	GtkWidget *image_file_chooser;
	GtkWidget *source_image_viewer;
	int image_input_type;

	void *main_data;
	void *main_widget;
} STABLE_DIFFUSION_LINE_ART_WIDGET;

#ifdef __cplusplus
extern "C" {
#endif

extern GtkWidget* MakeExtentionWidget(
	STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data,
	const char* lang_file_path,
	void* main_data,
	void* main_widget
);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_CONTROL_NET_WIDGET_H_ */
