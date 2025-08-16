#ifndef _INCLUDED_UPSCALE_WIDGET_H_
#define _INCLUDED_UPSCALE_WIDGET_H_

#include <gtk/gtk.h>
#include "upscale.h"
#include "utils.h"

typedef struct _UPSCALE_WIDGET_LABELS
{
	char *modes[NUM_UPSCALE_TYPE];
} UPSCALE_WIDGET_LABELS;

typedef struct _UPSCALE_WIDGETS
{
	UPSCALE_WIDGET_LABELS labels;
	eUPSCALE_TYPE type;
	GtkWidget *target_size;
	GtkWidget *stdout_viewer;
	GtkWidget *upscale_button;
	WATCH_STD_OUT log_watcher;
	int upscaled;
	const char *stable_diffusion_path;
	const char *output_directory_path;
	const char *python_path;
	const char *scripts_path;
	void *main_widget;
} UPSCALE_WIDGETS;

#ifdef __cplusplus
extern "C" {
#endif

extern void InitializeUpscaleWidgets(
	UPSCALE_WIDGETS* widgets,
	const char* stable_diffusion_path,
	const char* python_path,
	const char* scripts_path,
	const char* output_directory_path,
	const char* lang_file_path,
	void* main_widget
);
extern GtkWidget* MakeUpscaleWidget(UPSCALE_WIDGETS* widgets);

#ifdef __cplusplus
}
#endif

#endif	/* #ifndef _INCLUDED_UPSCALE_WIDGET_H_ */
