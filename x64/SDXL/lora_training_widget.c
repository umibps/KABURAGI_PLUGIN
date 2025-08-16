#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <string.h>
#include "lora_training_widget.h"
#include "stable_diffusion.h"
#include "stable_diffusion_widget.h"
#include "utils.h"
#include "../../gui/GTK/gtk_widgets.h"

#ifdef _MSC_VER
# include <direct.h>
# define getcwd _getcwd
# define chdir _chdir
#endif

#ifdef __cplusplus
extern "C" {
#endif

static void LoraCaptioningThresholdChanged(GtkAdjustment* adjustment, LORA_TRAINING_WIDGET* widget_data)
{
	widget_data->training->tagger_setting.threshold = gtk_adjustment_get_value(adjustment) * 0.01;
}

static void CheckButtonStateChanged(GtkWidget* button, int* store)
{
	*store = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button));
}

static void FileSelectButtonChanged(GtkWidget* button, char** path)
{
	g_free(*path);
	*path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(button));
}

static void IntegerValueChanged(GtkAdjustment* adjustment, int* store)
{
	*store = (int)gtk_adjustment_get_value(adjustment);
}

static void FloatValueChanged(GtkAdjustment* adjustment, FLOAT_T* store)
{
	*store = gtk_adjustment_get_value(adjustment);
}

void InitializeLoaraTrainingWidget(
	LORA_TRAINING_WIDGET* widget_data,
	LORA_TRAINING* training,
	void* main_data,
	void* main_widget
)
{
	(void)memset(widget_data, 0, sizeof(*widget_data));
	widget_data->training = training;
	widget_data->main_data = main_data;
	widget_data->main_widget = main_widget;
}


static int WatchLoraTrainingThread(LORA_TRAINING_WIDGET* widget_data)
{
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;

	main_widget = widget_data->main_widget;

	WatcherRun(&widget_data->log_watcher);
	if(widget_data->log_watcher.thread_end)
	{
		ReleaseWatchStdOut(&widget_data->log_watcher);

		(void)remove(widget_data->toml_file_path);

		AddTextToView(widget_data->stdout_viewer, "Lora Training end.\n");

		gtk_widget_set_sensitive(widget_data->start_button, TRUE);
		gtk_widget_set_sensitive(main_widget->generate_button, TRUE);

		return FALSE;
	}

	return TRUE;
}

static int WatchLoraTrainingCaptioningThread(LORA_TRAINING_WIDGET* widget_data)
{
#define CONFIG_FILE_NAME "config.toml"
	ARGUMENTS arguments;
	ENVIRONMENTS environments;
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	char path[4096];

	main_widget = widget_data->main_widget;

	WatcherRun(&widget_data->log_watcher);
	if(widget_data->log_watcher.thread_end)
	{
		char *python_path, *script_path;
		
		(void)sprintf(path, "%s/stable_diffusion/" CONFIG_FILE_NAME, main_widget->data->app->current_path);
		widget_data->toml_file_path = strdup(path);

		(void)sprintf(path, "%s/stable_diffusion/Train-Python", main_widget->data->app->current_path);
		python_path = strdup(path);
		(void)sprintf(path, "%s/Scripts", python_path);
		script_path = strdup(path);

		if(WriteTomlFile(widget_data->training, widget_data->toml_file_path) == FALSE)
		{
			gtk_widget_set_sensitive(widget_data->start_button, TRUE);
			gtk_widget_set_sensitive(main_widget->generate_button, TRUE);
			return FALSE;
		}

		ReleaseWatchStdOut(&widget_data->log_watcher);

		GetLoraTrainingCommand(widget_data->training, python_path, script_path,
			widget_data->toml_file_path, &arguments, &environments);

		if(arguments.num_arguments > 0)
		{
			GtkTextBuffer *buffer;


			AddTextToView(widget_data->stdout_viewer, "Lora Training start.\n");
			buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->stdout_viewer));

			InitializeWatchStdOut(&widget_data->log_watcher, widget_data->stdout_viewer, arguments.arguments,
				environments.environments, NULL, NULL, NULL, NULL);
			WatcherStartCommand(&widget_data->log_watcher, main_widget->data->python_path, widget_data);

			// (void)g_idle_add((GSourceFunc)WatchLoraTrainingThread, widget_data);
			(void)g_timeout_add(100, (GSourceFunc)WatchLoraTrainingThread, widget_data);
		}
		ReleaseArguments(&arguments);
		ReleasePythonEnvironments(&environments);

		free(script_path);
		free(python_path);

		return FALSE;
	}

	return TRUE;
}

static void StartTrainingButtonClicked(GtkWidget* button, LORA_TRAINING_WIDGET* widget_data)
{
	ARGUMENTS arguments;
	ENVIRONMENTS environments;
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	GtkTextBuffer *buffer;
	GtkTextIter start_iter;
	GtkTextIter end_iter;
	char path[4096];
	char *class_tokens;

	main_widget = widget_data->main_widget;

	if(widget_data->training->image_data_directory == NULL || *widget_data->training->image_data_directory == '\0'
		|| widget_data->training->base_model_path == NULL || *widget_data->training->base_model_path == '\0'
		|| widget_data->training->output_file_path == NULL || *widget_data->training->output_file_path == '\0')
	{
		return;
	}

	buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->class_token_editor));
	gtk_text_buffer_get_start_iter(buffer, &start_iter);
	gtk_text_buffer_get_end_iter(buffer, &end_iter);
	class_tokens = gtk_text_buffer_get_text(buffer, &start_iter, &end_iter, FALSE);
	if(class_tokens == NULL || *class_tokens == '\0')
	{
		return;
	}
	widget_data->training->class_token = class_tokens;

	GetCaptioningTaggerCommand(&widget_data->training->tagger_setting, main_widget->data->python_path,
		main_widget->data->scripts_path, widget_data->training->image_data_directory, &arguments, &environments);

	(void)getcwd(path, sizeof(path));

	if(arguments.num_arguments > 0)
	{
		GtkTextBuffer *buffer;

		gtk_widget_set_sensitive(widget_data->start_button, FALSE);
		gtk_widget_set_sensitive(main_widget->generate_button, FALSE);
		buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->stdout_viewer));
		gtk_text_buffer_set_text(buffer, "Captioning start\n", -1);

		InitializeWatchStdOut(&widget_data->log_watcher, widget_data->stdout_viewer, arguments.arguments,
			environments.environments, NULL, NULL, NULL, NULL);
		WatcherStartCommand(&widget_data->log_watcher, main_widget->data->python_path, widget_data);

		// (void)g_idle_add((GSourceFunc)WatchLoraTrainingCaptioningThread, widget_data);
		(void)g_timeout_add(100, (GSourceFunc)WatchLoraTrainingCaptioningThread, widget_data);
	}
	ReleaseArguments(&arguments);
	ReleasePythonEnvironments(&environments);

	chdir(path);
}

static const char* GetFileName(const char* path)
{
	const char *pointer, *result;
	pointer = result = path;

	if(pointer == NULL)
	{
		return NULL;
	}

	while(*pointer != '\0')
	{
		if(*pointer == '/' || *pointer == '\\')
		{
			result = pointer + 1;
		}
		pointer++;
	}
	return result;
}

static void OutputFileButtonClicked(GtkWidget* button, LORA_TRAINING_WIDGET* widget_data)
{
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	GtkWidget *dialog;
	GtkFileFilter *filter;

	main_widget = widget_data->main_widget;
	dialog = gtk_file_chooser_dialog_new("Save Model File",
		GTK_WINDOW(main_widget->data->app->widgets->window),
		GTK_FILE_CHOOSER_ACTION_SAVE,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		GTK_STOCK_SAVE, GTK_RESPONSE_OK,
		NULL
	);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_filter_add_pattern(filter, "*.[pP][tT][hH]");
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

	gtk_widget_show_all(dialog);
	if(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK)
	{
		char *path;
		const char *file_name;


		path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));

		if(path != NULL)
		{
			free(widget_data->training->output_file_path);
			widget_data->training->output_file_path = strdup(path);

			file_name = GetFileName(path);
			gtk_button_set_label(GTK_BUTTON(button), file_name);

			g_free(path);
		}
	}

	gtk_widget_destroy(dialog);
}

GtkWidget* MakeLoraTrainingWidget(LORA_TRAINING_WIDGET* widget_data)
{
	GtkWidget *main_box;
	GtkWidget *main_hbox;
	GtkWidget *left_vbox;
	GtkWidget *vbox, *hbox;
	GtkWidget *label;
	GtkWidget *scroll;
	GtkWidget *frame;
	GtkWidget *control;
	GtkFileFilter *filter;
	GtkAdjustment *adjustment;

	main_hbox = gtk_hbox_new(FALSE, 0);

	left_vbox = gtk_vbox_new(FALSE, 0);
	scroll = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scroll), left_vbox);
	gtk_box_pack_start(GTK_BOX(main_hbox), scroll, TRUE, TRUE, 0);

	frame = gtk_frame_new("Captioning setting");
	vbox = gtk_vbox_new(FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->tagger_setting.threshold * 100,
		0, 100, 1, 0, 0));
	control = SpinScaleNew(adjustment, "Threshold", 1);
	gtk_box_pack_start(GTK_BOX(vbox), control, TRUE, TRUE, 0);
	gtk_container_add(GTK_CONTAINER(frame), vbox);
	gtk_box_pack_start(GTK_BOX(left_vbox), frame, FALSE, FALSE, 2);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Base Model File : ");
	control = gtk_file_chooser_button_new("Select Model (.ckpt, .safetensors) File", GTK_FILE_CHOOSER_ACTION_OPEN);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_filter_add_pattern(filter, "*.[pP][tT][hH]");
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(control), filter);
	(void)g_signal_connect(G_OBJECT(control), "selection-changed",
		G_CALLBACK(FileSelectButtonChanged), &widget_data->training->base_model_path);
	if(widget_data->training->base_model_path != NULL
		&& *widget_data->training->base_model_path != '\0')
	{
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(control), widget_data->training->base_model_path);
	}
	else
	{
		char path[4096];
		(void)sprintf(path, "%s/stable_diffusion/ckpt", ((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app->current_path);
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(control), path);
	}
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Output Model File : ");
	control = gtk_button_new_with_label(widget_data->training->output_file_path == NULL
		? "Set Save File" : GetFileName(widget_data->training->output_file_path));
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(OutputFileButtonClicked), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Training Data Folder : ");
	control = gtk_file_chooser_button_new("Training Data Folder", GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
	(void)g_signal_connect(G_OBJECT(control), "selection-changed",
		G_CALLBACK(FileSelectButtonChanged), &widget_data->training->image_data_directory);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);
	if(widget_data->training->image_data_directory != NULL
		&& *widget_data->training->image_data_directory != '\0')
	{
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(control), widget_data->training->image_data_directory);
	}

	hbox = gtk_hbox_new(FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->prior_weight,
		0.1, 10, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "Prior Loss Weight", 2);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(FloatValueChanged), &widget_data->training->prior_weight);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->max_train_steps,
		1, 5000, 1, 0, 0));
	control = SpinScaleNew(adjustment, "Max Train Steps", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->max_train_steps);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Learning Rate : ");
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->learning_rate,
		1.0e-5, 1.0e-3, 1.0e-5, 0, 0));
	control = gtk_spin_button_new(adjustment, 1.0e-5, 5);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(FloatValueChanged), &widget_data->training->learning_rate);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->save_every_n_epochs, 0, 30,
		1, 0, 0));
	control = SpinScaleNew(adjustment, "Save Every N Epochs", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->save_every_n_epochs);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->save_every_n_epochs, 0, 30,
		1, 0, 0));
	control = SpinScaleNew(adjustment, "Network Dimension", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->network_dimension);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	control = gtk_check_button_new_with_label("Use xformers");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), widget_data->training->use_xformers);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(CheckButtonStateChanged), &widget_data->training->use_xformers);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	control = gtk_check_button_new_with_label("Cache Latents");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), widget_data->training->cache_latents);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(CheckButtonStateChanged), &widget_data->training->cache_latents);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	control = gtk_check_button_new_with_label("Gradient Checkpointing");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), widget_data->training->gradient_checkpointing);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(CheckButtonStateChanged), &widget_data->training->gradient_checkpointing);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	control = gtk_check_button_new_with_label("Enable Bucket");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), widget_data->training->enable_bucket);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(CheckButtonStateChanged), &widget_data->training->enable_bucket);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->resolution, 1, 4096,
		1, 0, 0));
	control = SpinScaleNew(adjustment, "Resolution", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->resolution);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->batch_size, 1, 1024,
		1, 0, 0));
	control = SpinScaleNew(adjustment, "Batch Size", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->batch_size);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->training->num_repeats, 1, 1024,
		1, 0, 0));
	control = SpinScaleNew(adjustment, "Repeats", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(IntegerValueChanged), &widget_data->training->num_repeats);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(left_vbox), hbox, FALSE, FALSE, 0);

	frame = gtk_frame_new("Class Tokens");
	scroll = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	widget_data->class_token_editor = control = gtk_text_view_new();
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scroll), control);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(control), GTK_WRAP_WORD);
	gtk_container_add(GTK_CONTAINER(frame), scroll);
	gtk_box_pack_start(GTK_BOX(left_vbox), frame, TRUE, TRUE, TRUE);

	scroll = gtk_scrolled_window_new(NULL, NULL);
	widget_data->stdout_viewer = control = gtk_text_view_new();
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scroll), control);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_text_view_set_editable(GTK_TEXT_VIEW(control), FALSE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(control), GTK_WRAP_WORD);
	gtk_box_pack_start(GTK_BOX(main_hbox), scroll, TRUE, TRUE, 0);

	scroll = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scroll), main_hbox);

	main_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), scroll, TRUE, TRUE, 0);

	widget_data->start_button = control = gtk_button_new_with_label("Start Training");
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(StartTrainingButtonClicked), widget_data);
	gtk_box_pack_start(GTK_BOX(main_box), control, FALSE, FALSE, 0);

	return main_box;
}

#ifdef __cplusplus
}
#endif
