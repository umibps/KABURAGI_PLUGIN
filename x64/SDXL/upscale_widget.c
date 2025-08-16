// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <string.h>
#include "upscale_widget.h"
#include "stable_diffusion_widget.h"
#include "utils.h"

#ifdef _MSC_VER
# include <direct.h>
# define getcwd _getcwd
# define chdir _chdir
#endif

#define DEFAULT_TARGET_SIZE 2048
#define MINIMUM_SIZE 128
#define MAXIMUM_SIZE 1024 * 128

#ifdef __cplusplus
extern "C" {
#endif

extern void ReadOutputFiles(STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget, const char* path, int* index);

static void ChangeComboBoxIndex(GtkWidget* combo, int* store)
{
	*store = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
}

void InitializeUpscaleWidgetLabels(UPSCALE_WIDGET_LABELS* labels, const char* lang_file_path)
{
	if(lang_file_path != NULL)
	{
	}
	else
	{
		labels->modes[UPSCALE_TYPE_REAL_ESRGAN] = "Real-ESRGAN";
		labels->modes[UPSCALE_TYPE_SWINIR] = "SwinIR";
	}
}

void InitializeUpscaleWidgets(
	UPSCALE_WIDGETS* widgets,
	const char* stable_diffusion_path,
	const char* python_path,
	const char* scripts_path,
	const char* output_directory_path,
	const char* lang_file_path,
	void* main_widget
)
{
	(void)memset(widgets, 0, sizeof(*widgets));
	InitializeUpscaleWidgetLabels(&widgets->labels, lang_file_path);
	widgets->stable_diffusion_path = stable_diffusion_path;
	widgets->python_path = python_path;
	widgets->scripts_path = scripts_path;
	widgets->output_directory_path = output_directory_path;
	widgets->main_widget = main_widget;
}

static int WatchUpscaleThread(UPSCALE_WIDGETS* widgets)
{
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	int num_outputs = 0;
	int index;
	int i;

	main_widget = (STABLE_DIFFUSION_PLUGIN_WIDGET*)widgets->main_widget;
	WatcherRun(&widgets->log_watcher);
	if(widgets->log_watcher.thread_end)
	{
		char input_path[4096];

		ReleaseWatchStdOut(&widgets->log_watcher);

		for(i=0; i<main_widget->num_generated; i++)
		{
			free(main_widget->pixels[i]);
			free(main_widget->generated_png_data[i]);
		}
		free(main_widget->pixels);
		free(main_widget->generated_png_data);
		free(main_widget->png_data_lengths);

		main_widget->pixels = NULL;
		main_widget->generated_png_data = NULL;
		main_widget->png_data_lengths = NULL;
		main_widget->num_generated = 0;

		CountOutputFiles(main_widget->data->output_directory_path, &num_outputs);

		if(num_outputs > 0)
		{
			main_widget->png_data_lengths = (size_t*)malloc(sizeof(size_t) * num_outputs);
			main_widget->pixels =
				(uint8**)malloc(sizeof(*main_widget->pixels) * num_outputs);
			main_widget->generated_png_data =
				(uint8**)malloc(sizeof(*main_widget->generated_png_data) * num_outputs);

			index = 0;
			ReadOutputFiles(main_widget, main_widget->data->output_directory_path, &index);
			main_widget->num_generated = index;

			main_widget->generated = index > 0;
		}

		gtk_widget_set_sensitive(widgets->upscale_button, TRUE);
		gtk_widget_set_sensitive(main_widget->generate_button, TRUE);
		
		(void)sprintf(input_path, "%s/base_image", widgets->stable_diffusion_path);
		g_rmdir(input_path);

		AddTextToView(widgets->stdout_viewer, "Upscale end.\n");
		widgets->upscaled = TRUE;

		return FALSE;
	}
	else
	{
		CountOutputFiles(main_widget->data->output_directory_path, &num_outputs);
		if(num_outputs == main_widget->data->num_generate)
		{
			widgets->log_watcher.thread_end= TRUE;
		}
	}

	return TRUE;
}

static void UpacaleButtonClicked(GtkWidget* button, UPSCALE_WIDGETS* widgets)
{
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	ARGUMENTS arguments;
	ENVIRONMENTS environments;
	GDir *directory;
	GdkPixbuf *pixbuf;
	const char *file_name;
	char input_path[4096];
	char file_path[4096];
	char copy_path[4096];
	int input_image_width = 0;
	int input_image_height = 0;
	int input_image_size = 0;
	int width, height;

	main_widget = (STABLE_DIFFUSION_PLUGIN_WIDGET*)widgets->main_widget;
	if(main_widget->generated == FALSE || main_widget->num_generated == FALSE)
	{
		return;
	}

	(void)sprintf(input_path, "%s/base_image", widgets->stable_diffusion_path);
	(void)g_mkdir(input_path);
	directory = g_dir_open(widgets->output_directory_path, FALSE, NULL);
	while((file_name = g_dir_read_name(directory)) != NULL)
	{
		(void)sprintf(file_path, "%s/%s", widgets->output_directory_path, file_name);
		if((pixbuf = gdk_pixbuf_new_from_file_utf8(file_path, NULL)) != NULL)
		{
			width = gdk_pixbuf_get_width(pixbuf);
			height = gdk_pixbuf_get_height(pixbuf);
			g_object_unref(pixbuf);
			if(width > input_image_width)
			{
				input_image_width = width;
			}
			if(height > input_image_height)
			{
				input_image_height = height;
			}
			(void)sprintf(copy_path, "%s/%s", input_path, file_name);
			(void)g_rename(file_path, copy_path);
		}
	}
	g_dir_close(directory);

	input_image_size = (width > height) ? width : height;
	GetUpscaleImagesCommand(widgets->type, input_path, widgets->output_directory_path,
		widgets->python_path, widgets->scripts_path, input_image_size,
			gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(widgets->target_size)), &arguments, &environments);

	(void)getcwd(file_path, sizeof(file_path));

	if(arguments.num_arguments > 0)
	{
		GtkTextBuffer *buffer;

		AddTextToView(widgets->stdout_viewer, "Upscale started...\n");

		gtk_widget_set_sensitive(widgets->upscale_button, FALSE);
		gtk_widget_set_sensitive(main_widget->generate_button, FALSE);
		buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets->stdout_viewer));
		gtk_text_buffer_set_text(buffer, "", -1);

		InitializeWatchStdOut(&widgets->log_watcher, widgets->stdout_viewer, arguments.arguments,
			environments.environments, NULL, NULL, NULL, NULL);
		WatcherStartCommand(&widgets->log_watcher, widgets->python_path, widgets);

		// (void)g_idle_add((GSourceFunc)WatchUpscaleThread, widgets);
		(void)g_timeout_add(100, (GSourceFunc)WatchUpscaleThread, widgets);
	}
	ReleaseArguments(&arguments);
	ReleasePythonEnvironments(&environments);

	chdir(file_path);
}

GtkWidget* MakeUpscaleWidget(UPSCALE_WIDGETS* widgets)
{
	GtkWidget *main_box;
	GtkWidget *layout;
	GtkWidget *label, *control;
	GtkWidget *scroll;
	int i;

	main_box = gtk_vbox_new(FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Mode : ");
#if GTK_MAJOR_VERSION <= 2
	control = gtk_combo_box_new_text();
#else
	control = gtk_combo_box_text_new();
#endif
	for(i=0; i<NUM_UPSCALE_TYPE; i++)
	{
#if GTK_MAJOR_VERSION <= 2
		gtk_combo_box_append_text(GTK_COMBO_BOX(control), widgets->labels.modes[i]);
#else
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), widgets->labels.modes[i]);
#endif
	}
	gtk_combo_box_set_active(GTK_COMBO_BOX(control), widgets->type);
	(void)g_signal_connect(G_OBJECT(control), "changed", G_CALLBACK(ChangeComboBoxIndex), &widgets->type);
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), layout, FALSE, FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Target Size");
	control = gtk_spin_button_new_with_range(MINIMUM_SIZE, MAXIMUM_SIZE, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(control), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(control), DEFAULT_TARGET_SIZE);
	widgets->target_size = control;
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), layout, FALSE, FALSE, 0);

	widgets->upscale_button = control = gtk_button_new_with_label("Upscale");
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(UpacaleButtonClicked), widgets);
	gtk_box_pack_start(GTK_BOX(main_box), control, FALSE, FALSE, 0);

	scroll = gtk_scrolled_window_new(NULL, NULL);
	gtk_box_pack_start(GTK_BOX(main_box), scroll, FALSE, FALSE, 0);

	widgets->stdout_viewer = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(widgets->stdout_viewer), FALSE);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scroll), widgets->stdout_viewer);
	gtk_box_pack_start(GTK_BOX(main_box), scroll, TRUE, TRUE, 0);

	return main_box;
}

#ifdef __cplusplus
}
#endif
