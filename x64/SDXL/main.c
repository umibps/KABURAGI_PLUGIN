// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include <zlib.h>
#include <libintl.h>
#include <glib/gstdio.h>
#include "../../plug_in.h"
#include "../../image_read_write.h"
#include "../../display.h"
#include "../../utils.h"
#include "../../memory_stream.h"
#include "../../gui/GTK/gtk_widgets.h"
#include "stable_diffusion.h"
#include "stable_diffusion_widget.h"
#include "extention_widget.h"
#include "upscale_widget.h"
#include "common_widget.h"
#include "utils.h"

#ifdef _MSC_VER
# include <direct.h>
# define getcwd _getcwd
# define chdir _chdir
#endif

#define _(STR) gettext(STR)

#ifdef __cplusplus
extern "C" {
#endif

void InitializeStableDiffusionLabel(STABLE_DIFFUSION_PLUGIN_WIDGET_LABELS* labels, const char* file_path)
{
	if(file_path != NULL)
	{
	}
	else
	{
		labels->schedulers[STABLE_DIFFUSION_SCHEDULER_TYPE_DPM_PLUSPLUS_2M_KARRAS] = "DPM++ 2M Karras";
		labels->schedulers[STABLE_DIFFUSION_SCHEDULER_TYPE_DDIM] = "DDIM";
		labels->schedulers[STABLE_DIFFUSION_SCHEDULER_TYPE_PNDM] = "PNDM";
		labels->schedulers[STABLE_DIFFUSION_SCHEDULER_TYPE_EULER] = "Euler";
	}
}

static CurrentTabChanged(
	GtkNotebook* notebook,
	GtkNotebookPage* page,
	int page_num,
	STABLE_DIFFUSION_PLUGIN_WIDGET* widget_data
)
{
	widget_data->current_tab_id = gtk_notebook_get_current_page(notebook);
}

static gboolean DisplayInputImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(plugin_widget->data->input_pixels != NULL)
	{
		if(plugin_widget->data->generate_type == STABLE_DIFFUSION_TYPE_TXT2IMG
			|| plugin_widget->data->generate_type == STABLE_DIFFUSION_TYPE_IMG2IMG)
		{
			double scale_width,	scale_height;
			scale_width = (double)plugin_widget->data->image_width / allocate.width;
			scale_height = (double)plugin_widget->data->image_height / allocate.height;
			image_scale = (scale_width < scale_height) ? scale_width : scale_height;

			surface = cairo_image_surface_create_for_data(plugin_widget->data->input_pixels,
				CAIRO_FORMAT_ARGB32, plugin_widget->data->image_width, plugin_widget->data->image_height,
					4 * plugin_widget->data->image_width);
			pattern = cairo_pattern_create_for_surface(surface);
			cairo_set_source(cairo_p, pattern);
			cairo_paint(cairo_p);
			cairo_pattern_destroy(pattern);
			cairo_surface_destroy(surface);
		}
		else
		{
#define DISPLAY_MASK_ALPHA 0.5
#define MASK_COLOR 1, 0, 0

			LAYER *select = GetSelectionArea(GetActiveDrawWindow(plugin_widget->data->app));
			cairo_surface_t *mask_surface;
			double scale_width,	scale_height;
			uint8 *masked = NULL;
			scale_width = (double)plugin_widget->data->image_width / allocate.width;
			scale_height = (double)plugin_widget->data->image_height / allocate.height;
			image_scale = (scale_width < scale_height) ? scale_width : scale_height;

			if(select != NULL)
			{
				masked = plugin_widget->data->mask_pixels;
				mask_surface = cairo_image_surface_create_for_data(plugin_widget->data->mask_pixels,
					CAIRO_FORMAT_A8, plugin_widget->data->image_width, plugin_widget->data->image_height,
						plugin_widget->data->mask_stride);
				cairo_save(cairo_p);
			}
			surface = cairo_image_surface_create_for_data(plugin_widget->data->input_pixels,
				CAIRO_FORMAT_ARGB32, plugin_widget->data->image_width, plugin_widget->data->image_height,
					4 * plugin_widget->data->image_width);
			pattern = cairo_pattern_create_for_surface(surface);
			cairo_set_source(cairo_p, pattern);
			cairo_paint(cairo_p);
			if(masked != NULL)
			{
				cairo_restore(cairo_p);
				cairo_set_source_rgba(cairo_p, MASK_COLOR, DISPLAY_MASK_ALPHA);
				cairo_mask_surface(cairo_p, mask_surface, 0, 0);
				cairo_surface_destroy(mask_surface);
			}
			cairo_pattern_destroy(pattern);
			cairo_surface_destroy(surface);
		}
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static gboolean DisplayOutputImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	cairo_matrix_t matrix;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(plugin_widget->pixels != NULL)
	{
		double scale_width,	scale_height;
		scale_width = (double)plugin_widget->output_image_width / allocate.width;
		scale_height = (double)plugin_widget->output_image_height / allocate.height;
		image_scale = (scale_width < scale_height) ? scale_width : scale_height;

		cairo_matrix_init_scale(&matrix, 1 / image_scale, 1 / image_scale);
		surface = cairo_image_surface_create_for_data(plugin_widget->pixels[plugin_widget->current_image],
			CAIRO_FORMAT_ARGB32, plugin_widget->output_image_width, plugin_widget->output_image_height,
				4 * plugin_widget->output_image_width);
		pattern = cairo_pattern_create_for_surface(surface);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_pattern_destroy(pattern);
		cairo_surface_destroy(surface);
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static void GenerateTypeRadioButtonToggled(GtkWidget* button, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	STABLE_DIFFUSION_PLUGIN_DATA *data = plugin_widget->data;
	DRAW_WINDOW *canvas = GetActiveDrawWindow(data->app);
	int image_size;
	int index = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "button_index"));

	if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)) != FALSE)
	{
		plugin_widget->data->generate_type = (eSTABLE_DIFFUSION_TYPE)index;
		switch(index)
		{
		case STABLE_DIFFUSION_TYPE_TXT2IMG:
			gtk_widget_set_sensitive(plugin_widget->input_image_frame, FALSE);
			break;
		case STABLE_DIFFUSION_TYPE_IMG2IMG:
			gtk_widget_set_sensitive(plugin_widget->input_image_frame, TRUE);

			if(data->device == STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING)
			{
				if(data->image_size > STABLE_DIFFUSION_MAX_IMAGE_SIZE)
				{
					image_size = STABLE_DIFFUSION_MAX_IMAGE_SIZE;
				}
			}
			else
			{
				image_size = data->image_size;
			}
			if(canvas != NULL)
			{
				UpdateInputImage(data);
			}
			else
			{
				free(data->input_pixels);
				data->input_pixels = NULL;
			}

			gtk_widget_queue_draw(plugin_widget->input_image_view);

			break;
		case STABLE_DIFFUSION_TYPE_INPAINT:
			gtk_widget_set_sensitive(plugin_widget->input_image_frame, TRUE);

			if(data->device == STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING)
			{
				if(data->image_size > STABLE_DIFFUSION_MAX_IMAGE_SIZE)
				{
					image_size = STABLE_DIFFUSION_MAX_IMAGE_SIZE;
				}
			}
			else
			{
				image_size = data->image_size;
			}
			if(canvas != NULL)
			{
				UpdateInputImage(data);
			}
			else
			{
				free(data->input_pixels);
				data->input_pixels = NULL;
			}

			gtk_widget_queue_draw(plugin_widget->input_image_view);

			break;
		}
	}
}

static void ChangeCalculateDevice(GtkWidget* combo, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	plugin_widget->data->device = (eSTABLE_DIFFUSION_DEVICE)gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
}

static void ClearOutputDirectory(const char* path)
{
	GDir *directory;
	const char *file_name;
	char file_path[4096];

	directory = g_dir_open(path, FALSE, NULL);
	while((file_name = g_dir_read_name(directory)) != NULL)
	{
		(void)sprintf(file_path, "%s/%s", path, file_name);
		g_remove(file_path);
	}
	g_dir_close(directory);
}

void ReadOutputFiles(STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget, const char* path, int* index)
{
	GDir *directory;
	const char *filename;
	char sub_path[4096];

	directory = g_dir_open(path, FALSE, NULL);
	while((filename = g_dir_read_name(directory)) != NULL)
	{
		GDir *sub_directory;
		(void)sprintf(sub_path, "%s/%s", path, filename);
		sub_directory = g_dir_open(sub_path, FALSE, NULL);
		if(sub_directory != NULL)
		{
			g_dir_close(sub_directory);
			ReadOutputFiles(plugin_widget, sub_path, index);
		}
		else
		{
			FILE *fp;
			MEMORY_STREAM stream = {0};
			int32 width, height, stride;
			(void)sprintf(sub_path, "%s/%s", path, filename);
			if((fp = fopen(sub_path, "rb")) != NULL)
			{
				size_t file_size;
				(void)fseek(fp, 0, SEEK_END);
				file_size = ftell(fp);
				plugin_widget->png_data_lengths[*index] = file_size;
				plugin_widget->generated_png_data[*index] = (uint8*)malloc(file_size);
				rewind(fp);
				(void)fread(plugin_widget->generated_png_data[*index], 1, file_size, fp);
				(void)fclose(fp);
				stream.buff_ptr = plugin_widget->generated_png_data[*index];
				stream.data_size = file_size;
				stream.block_size = 1;
				plugin_widget->pixels[*index] = ReadPNGStream(&stream, (stream_func_t)MemRead,
												&width, &height, &stride);
				plugin_widget->output_image_width = width,	plugin_widget->output_image_height = height;
				if(stride / width < 4)
				{
					uint8 *src = plugin_widget->pixels[*index];
					int x, y;
					plugin_widget->pixels[*index] = (uint8*)malloc(width * 4 * height);
					for(y=0; y<height; y++)
					{
						for(x=0; x<width; x++)
						{
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
							plugin_widget->pixels[*index][y*width*4+x*4+0] = src[y*stride+x*3+2];
							plugin_widget->pixels[*index][y*width*4+x*4+1] = src[y*stride+x*3+1];
							plugin_widget->pixels[*index][y*width*4+x*4+2] = src[y*stride+x*3+0];
#else
							plugin_widget->pixels[*index][y*width*4+x*4+0] = src[y*stride+x*3+0];
							plugin_widget->pixels[*index][y*width*4+x*4+1] = src[y*stride+x*3+1];
							plugin_widget->pixels[*index][y*width*4+x*4+2] = src[y*stride+x*3+2];
#endif
							plugin_widget->pixels[*index][y*width*4+x*4+3] = 0xFF;
						}
					}
					MemoryFree(src);
				}
				(*index)++;
			}
		}
	}
	g_dir_close(directory);
}

int WatchGenerateThread(STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	WatcherRun(&plugin_widget->log_watcher);
	if(plugin_widget->log_watcher.thread_end)
	{
		int num_outputs = 0;
		int index;
		int i;

		ReleaseWatchStdOut(&plugin_widget->log_watcher);

		if(plugin_widget->num_generated > 0)
		{
			for(i=0; i<plugin_widget->num_generated; i++)
			{
				free(plugin_widget->pixels[i]);
				free(plugin_widget->generated_png_data[i]);
			}
			free(plugin_widget->pixels);
			free(plugin_widget->generated_png_data);
			free(plugin_widget->png_data_lengths);

			plugin_widget->pixels = NULL;
			plugin_widget->generated_png_data = NULL;
			plugin_widget->png_data_lengths = NULL;
			plugin_widget->num_generated = 0;
		}

		CountOutputFiles(plugin_widget->data->output_directory_path, &num_outputs);

		if(num_outputs > 0)
		{
			plugin_widget->png_data_lengths = (size_t*)malloc(sizeof(size_t) * num_outputs);
			plugin_widget->pixels =
				(uint8**)malloc(sizeof(*plugin_widget->pixels) * num_outputs);
			plugin_widget->generated_png_data =
				(uint8**)malloc(sizeof(*plugin_widget->generated_png_data) * num_outputs);

			index = 0;
			ReadOutputFiles(plugin_widget, plugin_widget->data->output_directory_path, &index);
			plugin_widget->num_generated = index;

			if(num_outputs >= 2)
			{
				gtk_widget_set_sensitive(plugin_widget->next_button, TRUE);
			}

			plugin_widget->generated = index > 0;
		}

		gtk_widget_queue_draw(plugin_widget->output_image_view);

		gtk_widget_set_sensitive(plugin_widget->generate_button, TRUE);

		return FALSE;
	}
	else
	{
		int num_outputs = 0;
		CountOutputFiles(plugin_widget->data->output_directory_path, &num_outputs);
		if(num_outputs == plugin_widget->data->num_generate)
		{
			plugin_widget->log_watcher.thread_end = TRUE;
			g_io_channel_unref(plugin_widget->log_watcher.stdout_channel);
			g_io_channel_unref(plugin_widget->log_watcher.stderror_channel);
		}
	}

	return TRUE;
}

static void GenerateButtonClicked(GtkWidget* button, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	ARGUMENTS arguments;
	ENVIRONMENTS environments;
	GtkTextBuffer *text_buffer;
	GtkTextIter start_iter;
	GtkTextIter end_iter;
	char *model_file_path;
	char path[4096];
	char *text, *negative_text = NULL;
	char *current_path;

	text = gtk_combo_box_get_active_text(GTK_COMBO_BOX(plugin_widget->scheduler_selector));
	plugin_widget->data->scheduler = strdup(text);
	g_free(text);

	text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(plugin_widget->prompt_text_view));
	gtk_text_buffer_get_start_iter(text_buffer, &start_iter);
	gtk_text_buffer_get_end_iter(text_buffer, &end_iter);
	text = gtk_text_buffer_get_text(text_buffer, &start_iter, &end_iter, FALSE);

	if(text == NULL || *text == '\0')
	{
		GtkWidget *dialog;
		dialog = gtk_message_dialog_new(GTK_WINDOW(plugin_widget->data->app->widgets->window),
					GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
						"Prompt is empty.");
		(void)gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);

		return;
	}
	plugin_widget->data->prompt = text;

	plugin_widget->data->cfg_scale = gtk_adjustment_get_value(plugin_widget->cfg_scale_adjustment);

	if(plugin_widget->data->generate_type == STABLE_DIFFUSION_TYPE_INPAINT)
	{
		if(DrawWindowHasSelectionArea(GetActiveDrawWindow(plugin_widget->data->app)) == FALSE)
		{
			GtkWidget *dialog;
			dialog = gtk_message_dialog_new(GTK_WINDOW(plugin_widget->data->app->widgets->window),
						GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
							"Selection Area is needed for Mask of Inpaint.");
			(void)gtk_dialog_run(GTK_DIALOG(dialog));
			gtk_widget_destroy(dialog);

			return;
		}
	}

	text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(plugin_widget->negative_prompt_text_view));
	gtk_text_buffer_get_start_iter(text_buffer, &start_iter);
	gtk_text_buffer_get_end_iter(text_buffer, &end_iter);
	plugin_widget->data->negative_prompt = gtk_text_buffer_get_text(text_buffer, &start_iter, &end_iter, FALSE);

	plugin_widget->data->num_generate = (int)gtk_adjustment_get_value(plugin_widget->num_generate_adjustment);
	plugin_widget->data->num_steps = (int)gtk_adjustment_get_value(plugin_widget->num_steps_adjustment);
	plugin_widget->data->image_size = (int)gtk_adjustment_get_value(plugin_widget->size_adjustment);
	plugin_widget->data->strength = gtk_adjustment_get_value(plugin_widget->strength_adjustment) * 0.01;
	plugin_widget->data->seed = gtk_spin_button_get_value_as_int(
									GTK_SPIN_BUTTON(plugin_widget->seed_spin_button));
	plugin_widget->data->cfg_scale = gtk_adjustment_get_value(plugin_widget->cfg_scale_adjustment);
	plugin_widget->data->clip_skip = (int)gtk_adjustment_get_value(plugin_widget->clip_skip_adjustment);
	model_file_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(plugin_widget->check_point_file_chooser));
	if(plugin_widget->data->model_file_path == NULL || strcmp(plugin_widget->data->model_file_path, model_file_path) != 0)
	{
		plugin_widget->data->model_file_path = strdup(model_file_path);
	}
	g_free(model_file_path);
	
	(void)getcwd(path, sizeof(path));
	current_path = strdup(path);
	chdir(plugin_widget->data->python_path);

	GetStableDiffusionCommand(plugin_widget->data, &arguments, &environments);

	if(arguments.num_arguments > 0)
	{
		plugin_widget->generated = FALSE;
		plugin_widget->upscale.upscaled = FALSE;
		plugin_widget->num_generated = 0;

		text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(plugin_widget->stdout_viewer));
		gtk_text_buffer_set_text(text_buffer, "", -1);

		ClearOutputDirectory(plugin_widget->data->output_directory_path);

		gtk_widget_set_sensitive(plugin_widget->generate_button, FALSE);

		InitializeWatchStdOut(&plugin_widget->log_watcher, plugin_widget->stdout_viewer, arguments.arguments,
				environments.environments, NULL, NULL, NULL, NULL);
		WatcherStartCommand(&plugin_widget->log_watcher, plugin_widget->data->python_path, plugin_widget);

		// (void)g_idle_add((GSourceFunc)WatchGenerateThread, plugin_widget);
		(void)g_timeout_add(100, (GSourceFunc)WatchGenerateThread, plugin_widget);
	}

	ReleaseArguments(&arguments);
	ReleasePythonEnvironments(&environments);

	chdir(current_path);

	g_free(plugin_widget->data->prompt);
}

static void SafetyCheckButtonClicked(GtkWidget* button, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widgets)
{
	plugin_widgets->data->safety_check = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button));
}

static void PreviousButtonCallback(GtkWidget* button, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	if(plugin_widget->generated)
	{
		if(plugin_widget->current_image > 0)
		{
			plugin_widget->current_image--;
			if(plugin_widget->current_image == 0)
			{
				gtk_widget_set_sensitive(button, FALSE);
			}
			gtk_widget_queue_draw(plugin_widget->output_image_view);

			if(plugin_widget->current_image < plugin_widget->num_generated - 1)
			{
				gtk_widget_set_sensitive(plugin_widget->next_button, TRUE);
			}
		}
	}
}

static void NextButtonCallback(GtkWidget* button, STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget)
{
	if(plugin_widget->generated)
	{
		if(plugin_widget->current_image <= plugin_widget->num_generated - 1)
		{
			plugin_widget->current_image++;
			if(plugin_widget->current_image == plugin_widget->num_generated - 1)
			{
				gtk_widget_set_sensitive(button, FALSE);
			}
			gtk_widget_queue_draw(plugin_widget->output_image_view);
		}

		if(plugin_widget->current_image > 0 && plugin_widget->num_generated >= 2)
		{
			gtk_widget_set_sensitive(plugin_widget->previous_button, TRUE);
		}
	}
}

#define PREVIOUS_NEXT_BUTTON_IMAGE_SIZE 32
static void MakeOutputImageSelectButtons(STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget, GtkWidget* vbox)
{
	GtkWidget *hbox;
	GtkWidget *image;
	GdkPixbuf *pixel_buffer;
	cairo_t *cairo_p;
	cairo_surface_t *surface;
	int stride;
	uint8 *pixels, *row_data;
	uint8 *image_pixels;
	int i, j;

	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

	pixel_buffer = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8,
						PREVIOUS_NEXT_BUTTON_IMAGE_SIZE, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE);
	stride = gdk_pixbuf_get_rowstride(pixel_buffer);
	pixels = (uint8*)malloc(PREVIOUS_NEXT_BUTTON_IMAGE_SIZE * stride);
	(void)memset(pixels, 0, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE * stride);
	row_data = (uint8*)malloc(stride);

	surface = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_ARGB32, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE,
				PREVIOUS_NEXT_BUTTON_IMAGE_SIZE, stride);
	cairo_p = cairo_create(surface);

	cairo_set_source_rgb(cairo_p, 0, 0, 0);
	cairo_move_to(cairo_p, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE, 0);
	cairo_line_to(cairo_p, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE);
	cairo_line_to(cairo_p, 0, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE / 2);
	cairo_close_path(cairo_p);
	cairo_fill(cairo_p);
	image_pixels = gdk_pixbuf_get_pixels(pixel_buffer);
	(void)memcpy(image_pixels, pixels, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE * stride);
	image = gtk_image_new_from_pixbuf(pixel_buffer);
	plugin_widget->previous_button = gtk_button_new();
	gtk_container_add(GTK_CONTAINER(plugin_widget->previous_button), image);
	gtk_box_pack_start(GTK_BOX(hbox), plugin_widget->previous_button, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(plugin_widget->previous_button, FALSE);
	(void)g_signal_connect(G_OBJECT(plugin_widget->previous_button), "clicked",
		G_CALLBACK(PreviousButtonCallback), plugin_widget);

	for(i=0; i<PREVIOUS_NEXT_BUTTON_IMAGE_SIZE; i++)
	{
		for(j=0; j<PREVIOUS_NEXT_BUTTON_IMAGE_SIZE; j++)
		{
			row_data[j*4+0] = pixels[i*stride + (PREVIOUS_NEXT_BUTTON_IMAGE_SIZE-j-1)*4+0];
			row_data[j*4+1] = pixels[i*stride + (PREVIOUS_NEXT_BUTTON_IMAGE_SIZE-j-1)*4+1];
			row_data[j*4+2] = pixels[i*stride + (PREVIOUS_NEXT_BUTTON_IMAGE_SIZE-j-1)*4+2];
			row_data[j*4+3] = pixels[i*stride + (PREVIOUS_NEXT_BUTTON_IMAGE_SIZE-j-1)*4+3];
		}
		(void)memcpy(&pixels[i*stride], row_data, stride);
	}
	pixel_buffer = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8,
						PREVIOUS_NEXT_BUTTON_IMAGE_SIZE, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE);
	image_pixels = gdk_pixbuf_get_pixels(pixel_buffer);
	(void)memcpy(image_pixels, pixels, PREVIOUS_NEXT_BUTTON_IMAGE_SIZE * stride);
	image = gtk_image_new_from_pixbuf(pixel_buffer);
	plugin_widget->next_button = gtk_button_new();
	gtk_container_add(GTK_CONTAINER(plugin_widget->next_button), image);
	gtk_box_pack_start(GTK_BOX(hbox), plugin_widget->next_button, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(plugin_widget->next_button, FALSE);
	(void)g_signal_connect(G_OBJECT(plugin_widget->next_button), "clicked",
		G_CALLBACK(NextButtonCallback), plugin_widget);

	cairo_destroy(cairo_p);
	cairo_surface_destroy(surface);
	free(row_data);
	free(pixels);
}

void InitializeStableDiffusionWidget(
	STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget,
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	const char* language_file_path,
	GtkWidget* box
)
{
	DRAW_WINDOW *canvas;
	GtkWidget *hbox, *vbox, *divide_box;
	GtkWidget *hpaned;
	GtkWidget *frame_box;
	GtkWidget *frame;
	GtkWidget *label;
	GtkWidget *control;
	GtkWidget *layout;
	GtkWidget *separate;
	GtkFileChooser *file_chooser;
	GtkFileFilter *filter;
	GtkTooltips *tooltips;
	int i;

	(void)memset(plugin_widget, 0, sizeof(*plugin_widget));

	InitializeStableDiffusionLabel(&plugin_widget->labels, language_file_path);

	canvas = GetActiveDrawWindow(data->app);
	plugin_widget->data = data;

	hpaned = gtk_hpaned_new();
	gtk_box_pack_start(GTK_BOX(box), hpaned, FALSE, FALSE, 2);

	vbox = gtk_vbox_new(FALSE, 0);
	gtk_paned_add1(GTK_PANED(hpaned), vbox);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	label = gtk_label_new("Compute Device : ");
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	control = gtk_combo_box_new_text();
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "CUDA");
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "CPU");
# ifdef _WIN32
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Direct ML");
# endif
#else
	control = gtk_combo_box_text_new();
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "CUDA");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "CPU");
# ifdef _WIN32
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Direct ML");
# endif
#endif
	gtk_combo_box_set_active(GTK_COMBO_BOX(control), plugin_widget->data->device);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);
	(void)g_signal_connect(G_OBJECT(control), "changed", G_CALLBACK(ChangeCalculateDevice), plugin_widget);

	frame = gtk_frame_new("Generate Type");
	gtk_box_pack_start(GTK_BOX(vbox), frame, FALSE, FALSE, 0);
	frame_box = gtk_vbox_new(FALSE, 0);
	gtk_container_add(GTK_CONTAINER(frame), frame_box);
	plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG] =
		gtk_radio_button_new_with_label(NULL, "txt2img");
	g_object_set_data(G_OBJECT(
		plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG]), "button_index",
			GINT_TO_POINTER(STABLE_DIFFUSION_TYPE_TXT2IMG));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(
		plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG]), TRUE);
	(void)g_signal_connect(G_OBJECT(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG]),
		"toggled", G_CALLBACK(GenerateTypeRadioButtonToggled), plugin_widget);
	gtk_box_pack_start(GTK_BOX(frame_box), plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG],
						FALSE, FALSE, 0);
	plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_IMG2IMG] =
		gtk_radio_button_new_with_label(gtk_radio_button_get_group(GTK_RADIO_BUTTON(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG])), "img2img");
	gtk_widget_set_sensitive(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_IMG2IMG], canvas != NULL);
	g_object_set_data(G_OBJECT(
		plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_IMG2IMG]), "button_index",
			GINT_TO_POINTER(STABLE_DIFFUSION_TYPE_IMG2IMG));
	(void)g_signal_connect(G_OBJECT(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_IMG2IMG]),
		"toggled", G_CALLBACK(GenerateTypeRadioButtonToggled), plugin_widget);
	gtk_box_pack_start(GTK_BOX(frame_box), plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_IMG2IMG],
						FALSE, FALSE, 0);
	plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_INPAINT] =
		gtk_radio_button_new_with_label(gtk_radio_button_get_group(GTK_RADIO_BUTTON(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_TXT2IMG])), "inpaint");
	gtk_widget_set_sensitive(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_INPAINT], canvas != NULL);
	g_object_set_data(G_OBJECT(
		plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_INPAINT]), "button_index",
			GINT_TO_POINTER(STABLE_DIFFUSION_TYPE_INPAINT));
	(void)g_signal_connect(G_OBJECT(plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_INPAINT]),
		"toggled", G_CALLBACK(GenerateTypeRadioButtonToggled), plugin_widget);
	gtk_box_pack_start(GTK_BOX(frame_box), plugin_widget->genrate_type_radio_buttons[STABLE_DIFFUSION_TYPE_INPAINT],
						FALSE, FALSE, 0);

	separate = gtk_hseparator_new();
	gtk_box_pack_start(GTK_BOX(vbox), separate, FALSE, FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, TRUE, TRUE, 0);
	label = gtk_label_new("Prompt:");
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	plugin_widget->prompt_text_view = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(plugin_widget->prompt_text_view), GTK_WRAP_WORD);
	gtk_box_pack_start(GTK_BOX(layout), plugin_widget->prompt_text_view, TRUE, TRUE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 4);
	label = gtk_label_new("Negative Prompt:");
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	plugin_widget->negative_prompt_text_view = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(plugin_widget->negative_prompt_text_view), GTK_WRAP_WORD);
	gtk_box_pack_start(GTK_BOX(layout), plugin_widget->negative_prompt_text_view, TRUE, TRUE, 0);

	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	plugin_widget->size_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->image_size, OUTPUT_MINIMUM_SIZE, OUTPUT_MAXIMUM_SIZE, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->size_adjustment, "Image Size", 0);
	gtk_box_pack_start(GTK_BOX(vbox), control, FALSE, FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	divide_box = gtk_vbox_new(FALSE, 0);
	label = gtk_label_new("Scheduler");
#if GTK_MAJOR_VERSION <= 2
	control = gtk_combo_box_new_text();
#else
	control = gtk_combo_box_text_new();
#endif
	plugin_widget->scheduler_selector = control;
	for(i=0; i<NUM_STABLE_DIFFUSION_SCHEDULER_TYPE; i++)
	{
#if GTK_MAJOR_VERSION <= 2
		gtk_combo_box_append_text(GTK_COMBO_BOX(control), plugin_widget->labels.schedulers[i]);
#else
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), plugin_widget->labels.schedulers[i]);
#endif
		if(plugin_widget->data->scheduler != NULL)
		{
			if(strcmp(plugin_widget->data->scheduler, plugin_widget->labels.schedulers[i]) == 0)
			{
				gtk_combo_box_set_active(GTK_COMBO_BOX(control), i);
			}
		}
	}
	if(plugin_widget->data->scheduler == NULL)
	{
		gtk_combo_box_set_active(GTK_COMBO_BOX(control), 0);
	}

	gtk_box_pack_start(GTK_BOX(divide_box), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(divide_box), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(layout), divide_box, FALSE, FALSE, 0);
	plugin_widget->num_generate_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->num_generate, MINIMUM_GENERATE,
												MAXIMUM_GENERATE, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->num_generate_adjustment, "Number of Generate Images", 0);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	label = gtk_label_new("Seed:");
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	plugin_widget->seed_spin_button = gtk_spin_button_new_with_range(
		-1, INT_MAX, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(plugin_widget->seed_spin_button), plugin_widget->data->seed);
	gtk_box_pack_start(GTK_BOX(layout), plugin_widget->seed_spin_button, FALSE, FALSE, 0);
	tooltips = gtk_tooltips_new();
	gtk_tooltips_set_tip(tooltips, plugin_widget->seed_spin_button, "If seed value is -1, random seed is set to time value", NULL);
	control = gtk_check_button_new_with_label("Safety check for NSFW");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), plugin_widget->data->safety_check);
	(void)g_signal_connect(G_OBJECT(control), "toggled", G_CALLBACK(SafetyCheckButtonClicked), plugin_widget);
	gtk_box_pack_start(GTK_BOX(layout), control, FALSE, FALSE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	plugin_widget->cfg_scale_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->cfg_scale, 0.1, 200, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->cfg_scale_adjustment, "Guidance Scale", 1);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);
	plugin_widget->num_steps_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->num_steps, 1, 200, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->num_steps_adjustment, "Number of Steps", 0);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);

	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	plugin_widget->clip_skip_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->clip_skip,
				0, 12, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->clip_skip_adjustment, "Clip Skip", 0);
	gtk_box_pack_start(GTK_BOX(layout), control, FALSE, FALSE, 0);

	separate = gtk_hseparator_new();
	gtk_box_pack_start(GTK_BOX(vbox), separate, FALSE, FALSE, 0);

	control = gtk_file_chooser_button_new("Select Model (.ckpt, .safetensors) File", GTK_FILE_CHOOSER_ACTION_OPEN);
	plugin_widget->check_point_file_chooser = control;
	file_chooser = GTK_FILE_CHOOSER(control);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_chooser_add_filter(file_chooser, filter);
	if(plugin_widget->data->model_file_path != NULL && *plugin_widget->data->model_file_path != '\0')
	{
		gtk_file_chooser_select_uri(file_chooser, plugin_widget->data->model_file_path);
	}
	else
	{
		char path[4096];
		(void)sprintf(path, "%s/stable_diffusion/ckpt", plugin_widget->data->app->current_path);
		gtk_file_chooser_select_uri(file_chooser, path);
	}
	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	label = gtk_label_new("Model File:");
	gtk_box_pack_start(GTK_BOX(layout), label, FALSE, FALSE, 0);
	//control = gtk_file_chooser_button_new_with_dialog(file_dialog);
	gtk_box_pack_start(GTK_BOX(layout), control, TRUE, TRUE, 0);

	separate = gtk_hseparator_new();
	gtk_box_pack_start(GTK_BOX(vbox), separate, FALSE, FALSE, 0);

	plugin_widget->input_image_frame = frame = gtk_frame_new("Input Image");
	frame_box = gtk_vbox_new(FALSE, 0);
	gtk_container_add(GTK_CONTAINER(frame), frame_box);
	gtk_box_pack_start(GTK_BOX(vbox), frame, TRUE, TRUE, 0);
	plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]
		= gtk_radio_button_new_with_label(NULL, "Input Image from Canvas");
	gtk_box_pack_start(GTK_BOX(frame_box), plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS],
		FALSE, FALSE, 0);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), TRUE);
	layout = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(frame_box), layout, FALSE, FALSE, 0);
	plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]
		= gtk_radio_button_new_with_label(gtk_radio_button_get_group(GTK_RADIO_BUTTON(plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])),
			"Input Image from Layer");
	gtk_box_pack_start(GTK_BOX(layout), plugin_widget->input_image_radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	control = gtk_combo_box_new_text();
#else
	control = gtk_combo_box_text_new();
#endif
	InitializeLayerSelector(control, GetActiveDrawWindow(data->app));
	gtk_box_pack_start(GTK_BOX(layout), control, FALSE, FALSE, 0);
	plugin_widget->strength_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(plugin_widget->data->strength*100, 0, 100, 1, 0, 0));
	control = SpinScaleNew(plugin_widget->strength_adjustment, "Strength", 1);
	gtk_box_pack_start(GTK_BOX(frame_box), control, FALSE, FALSE, 0);
	plugin_widget->input_image_view = gtk_drawing_area_new();
	gtk_box_pack_start(GTK_BOX(frame_box), plugin_widget->input_image_view, TRUE, TRUE, 0);
	gtk_widget_set_events(plugin_widget->input_image_view, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(plugin_widget->input_image_view, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(plugin_widget->input_image_view), "expose_event", G_CALLBACK(DisplayInputImage), plugin_widget);
#else
	(void)g_signal_connect(G_OBJECT(plugin_widget->input_image_view), "draw", G_CALLBACK(DisplayInputImage), plugin_widget);
#endif
	gtk_widget_set_sensitive(frame, FALSE);

	separate = gtk_hseparator_new();
	gtk_box_pack_start(GTK_BOX(vbox), separate, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	vbox = gtk_vbox_new(FALSE, 0);
	gtk_paned_add2(GTK_PANED(hpaned), hbox);
	gtk_box_pack_start(GTK_BOX(hbox), vbox, FALSE, FALSE, 3);

	plugin_widget->output_image_view = gtk_drawing_area_new();
	gtk_box_pack_start(GTK_BOX(vbox), plugin_widget->output_image_view, FALSE, FALSE, 0);
	gtk_widget_set_events(plugin_widget->output_image_view, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(plugin_widget->output_image_view, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(plugin_widget->output_image_view), "expose_event", G_CALLBACK(DisplayOutputImage), plugin_widget);
#else
	(void)g_signal_connect(G_OBJECT(plugin_widget->output_image_view), "draw", G_CALLBACK(DisplayOutputImage), plugin_widget);
#endif
	MakeOutputImageSelectButtons(plugin_widget, vbox);

#define STD_OUT_VIEWR_SIZE 300
	layout = gtk_scrolled_window_new(NULL, NULL);
	gtk_widget_set_size_request(layout, STD_OUT_VIEWR_SIZE, STD_OUT_VIEWR_SIZE);
	gtk_box_pack_start(GTK_BOX(hbox), layout, TRUE, TRUE, 0);

	plugin_widget->stdout_viewer = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(plugin_widget->stdout_viewer), FALSE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(plugin_widget->stdout_viewer), GTK_WRAP_WORD);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(layout), plugin_widget->stdout_viewer);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(layout), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
}

static void MakePluginMainWidget(
	STABLE_DIFFUSION_PLUGIN_WIDGET* plugin_widget,
	STABLE_DIFFUSION_PLUGIN_DATA* data,
	GtkWidget* box
)
{
	GtkWidget *main_tabs, *tab_label, *tab_box;

	main_tabs = gtk_notebook_new();

	tab_label = gtk_label_new("Main");
	tab_box = gtk_vbox_new(FALSE, 0);
	InitializeStableDiffusionWidget(plugin_widget, data, NULL, tab_box);
	InitializeLoaraTrainingWidget(&plugin_widget->lora_training, &data->lora_training, data, plugin_widget);
	gtk_notebook_append_page(GTK_NOTEBOOK(main_tabs), tab_box, tab_label);

	tab_label = gtk_label_new("Extentions");
	tab_box = MakeExtentionWidget(&plugin_widget->extention, NULL, data, plugin_widget);
	gtk_notebook_append_page(GTK_NOTEBOOK(main_tabs), tab_box, tab_label);

	InitializeUpscaleWidgets(&plugin_widget->upscale, data->stable_diffusion_path, data->python_path,
		data->scripts_path, data->output_directory_path, NULL, plugin_widget);

	tab_label = gtk_label_new("Upscale");
	tab_box = MakeUpscaleWidget(&plugin_widget->upscale);
	gtk_notebook_append_page(GTK_NOTEBOOK(main_tabs), tab_box, tab_label);

	/*
	tab_label = gtk_label_new("LoRA Training");
	tab_box = MakeLoraTrainingWidget(&plugin_widget->lora_training);
	gtk_notebook_append_page(GTK_NOTEBOOK(main_tabs), tab_box, tab_label);
	*/

	gtk_box_pack_start(GTK_BOX(box), main_tabs, FALSE, FALSE, 0);
}

static void DeleteSubDirectory(GDir* directory, const char* path)
{
	const char *filename;
	char sub_path[4096];

	while((filename = g_dir_read_name(directory)) != NULL)
	{
		GDir *sub_directory;
		(void)sprintf(sub_path, "%s/%s", path, filename);
		sub_directory = g_dir_open(sub_path, FALSE, NULL);
		if(sub_directory != NULL)
		{
			DeleteSubDirectory(sub_directory, sub_path);
			g_dir_close(sub_directory);
			g_rmdir(sub_path);
		}
		else
		{
			g_remove(sub_path);
		}
	}
}

static void ReleaseStableDiffusionWidget(STABLE_DIFFUSION_PLUGIN_WIDGET* widgets)
{
	int i;

	ReleaseStableDiffusionPlugin(widgets->data);
	for(i=0; i<widgets->num_generated; i++)
	{
		free(widgets->generated_png_data[i]);
	}
	free(widgets->png_data_lengths);
	free(widgets->generated_png_data);
}

G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{
#define DEFAULT_WINDOW_WIDTH 800
#define DEFAULT_WINDOW_HEIGHT 600
	STABLE_DIFFUSION_PLUGIN_DATA data = {0};
	STABLE_DIFFUSION_PLUGIN_WIDGET widgets = {0};
	GtkWidget *dialog;
	GtkWidget *scrolled_window;
	GtkWidget *vbox;
	GDir *directory;
	char path[4096];
	char *input_image_path, *mask_image_path, *output_path, *stable_diffusion_path = NULL,
			*diffusers_path = NULL, *script_path, *python_path, *model_file_path = NULL,
			*control_net_path = NULL, *vae_path = NULL;
	int window_width = DEFAULT_WINDOW_WIDTH, window_height = DEFAULT_WINDOW_HEIGHT;
	int result;
	int i;

	(void)sprintf(path, "%s/SDXL", app->current_path);
	stable_diffusion_path = strdup(path);
	directory = g_dir_open(path, FALSE, NULL);
	if(directory == NULL)
	{
		return EXIT_FAILURE;
	}
	else
	{
		g_dir_close(directory);
		(void)sprintf(path, "%s/SDXL/Python3-10-8", app->current_path);
		python_path = strdup(path);

		(void)sprintf(path, "%s/SDXL/Python3-10-8/Scripts", app->current_path);
		script_path = strdup(path);
	
#ifdef _WIN32
		{
			char set_path[4096 * 4];
			char *before_value = getenv("PATH");
			if(before_value != NULL)
			{
				if(strstr(before_value, python_path) == NULL)
				{
					(void)sprintf(set_path, "PATH=%s;%s;%s", before_value, python_path, script_path);
					(void)putenv(set_path);
				}
			}
			else
			{
				
				(void)sprintf(set_path, "PATH=%s;%s", python_path, script_path);
				(void)putenv(set_path);
			}

			before_value = getenv("PYTHONPATH");
			if(before_value != NULL)
			{
				if(strstr(before_value, python_path) == NULL)
				{
					(void)sprintf(set_path, "PYTHONPATH=%s;%s\\Lib;%s\\Lib\\site-packages;%s;%s\\python310.zip",
									before_value, python_path, python_path, python_path, script_path, python_path);
					(void)putenv(set_path);
				}
			}
			else
			{
				(void)sprintf(set_path, "PYTHONPATH=%s;%s\\Lib;%s\\Lib\\site-packages;%s;%s\\python310.zip",
								python_path, python_path, python_path, script_path, python_path);
				(void)putenv(set_path);
			}

			before_value = getenv("PYTHONHOME");
			if(before_value != NULL)
			{
				if(strstr(before_value, python_path) == NULL)
				{
					(void)sprintf(set_path, "PYTHONHOME=%s;%s", before_value, python_path);
					(void)putenv(set_path);
				}
			}
			else
			{
				(void)sprintf(set_path, "PYTHONHOME=%s;%s", python_path, script_path);
				(void)putenv(set_path);
			}
		}
#endif

		if(model_file_path == NULL)
		{
			(void)sprintf(path, "%s/SDXL/ckpt", app->current_path);
			if((directory = g_dir_open(path, FALSE, NULL)) != NULL)
			{
				const char *filename;
				while((filename = g_dir_read_name(directory)) != NULL)
				{
					size_t length = strlen(filename);
					if(length >= 5)
					{
						if(StringCompareIgnoreCase(".ckpt", &filename[length-5]) == 0)
						{
							char *temp_path;
							(void)sprintf(path, "%s/SDXL/ckpt/%s", app->current_path, filename);
							temp_path = (char*)malloc(strlen(path)+1);
							(void)strcpy(temp_path, path);
							model_file_path = temp_path;
							break;
						}
					}
				}
				g_dir_close(directory);
			}
		}

		if(control_net_path == NULL)
		{
			(void)sprintf(path, "%s/SDXL/ControlNetModels", app->current_path);
			control_net_path = strdup(path);
		}

		if(vae_path == NULL)
		{
			(void)sprintf(path, "%s/SDXL/VaeModels", app->current_path);
			vae_path = strdup(path);
		}
	}

	(void)sprintf(path, "%s/SDXL/input", app->current_path);
	directory = g_dir_open(path, FALSE, NULL);
	if(directory == NULL)
	{
		if(g_mkdir(path, 0x777) != EXIT_SUCCESS)
		{
			return EXIT_FAILURE;
		}
	}
	else
	{
		g_dir_close(directory);
	}
	(void)sprintf(path, "%s/SDXL/input/input.png", app->current_path);
	input_image_path = strdup(path);
	(void)sprintf(path, "%s/SDXL/input/mask.png", app->current_path);
	mask_image_path = strdup(path);
	(void)sprintf(path, "%s/SDXL/Models", app->current_path);
	diffusers_path = strdup(path);

	(void)sprintf(path, "%s/SDXL/output", app->current_path);
	directory = g_dir_open(path, FALSE, NULL);
	if(directory == NULL)
	{
		if(g_mkdir(path, 0x777) != EXIT_SUCCESS)
		{
			return EXIT_FAILURE;
		}
		output_path = strdup(path);
	}
	else
	{
		const char *filename;

		output_path = strdup(path);

		while((filename = g_dir_read_name(directory)) != NULL)
		{
			GDir *sub_directory;
			(void)sprintf(path, "%s/SDXL/output/%s", app->current_path, filename);
			sub_directory = g_dir_open(path, FALSE, NULL);
			if(sub_directory != NULL)
			{
				DeleteSubDirectory(sub_directory, path);
				g_rmdir(path);
			}
			else
			{
				g_remove(path);
			}
		}
		g_dir_close(directory);
	}

	InitializeStableDiffusionPlugin(&data, input_image_path, mask_image_path, stable_diffusion_path, python_path,
			script_path, output_path, model_file_path, diffusers_path, control_net_path, vae_path, app);
	(void)sprintf(path, "%s/SDXL/setting.ini", app->current_path);
	StableDiffusionReadInitializeFile(&data, path, &window_width, &window_height);
	ReadStableDiffusionExtentionInitializeFile(&data.extention, path);
	scrolled_window = gtk_scrolled_window_new(NULL, NULL);
	vbox = gtk_vbox_new(FALSE, 0);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scrolled_window), vbox);
	dialog = gtk_dialog_new_with_buttons("Stable Diffusion XL",
		GTK_WINDOW(app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_STOCK_OK, GTK_RESPONSE_OK,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		NULL
	);
	gtk_window_set_default_size(GTK_WINDOW(dialog), window_width, window_height);
	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), scrolled_window, TRUE, TRUE, 0);
	MakePluginMainWidget(&widgets, &data, vbox);
	
	widgets.generate_button = gtk_button_new_with_label("Generate");
	(void)g_signal_connect(G_OBJECT(widgets.generate_button), "clicked", G_CALLBACK(GenerateButtonClicked), &widgets);
	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),
			widgets.generate_button, FALSE, FALSE, 0);

	gtk_widget_show_all(dialog);

	result = gtk_dialog_run(GTK_DIALOG(dialog));
	if(result == GTK_RESPONSE_OK)
	{
		GtkAllocation allocation;
		if(widgets.generated)
		{
			DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
			if(canvas != NULL)
			{
				LAYER **new_layers;
				LAYER *previous_layer;
				uint8 **png_datas;
				int width, height;

				width = GetDrawWindowWidth(canvas);
				height = GetDrawWindowHeight(canvas);
				if(widgets.num_generated > 0)
				{
					new_layers = (LAYER**)malloc(sizeof(*new_layers) * widgets.num_generated);
					png_datas = (uint8**)malloc(sizeof(*png_datas) * widgets.num_generated);
					previous_layer = GetActiveLayer(canvas);
					for(i=0; i<widgets.num_generated; i++)
					{
						int index = 1;
						char layer_name[1024];

						(void)sprintf(layer_name, "Generated Layer %d", index);
						while(CorrectLayerName(GetBottomLayer(canvas), layer_name) == 0)
						{
							index++;
							(void)sprintf(layer_name, "Generated Layer %d", index);
						}

						new_layers[i] = CreateLayer(0, 0, width, height, 4, TYPE_NORMAL_LAYER, previous_layer,
							GetNextLayer(previous_layer), layer_name, canvas);
						ScaleImage(widgets.pixels[i], widgets.output_image_width, widgets.output_image_height,
							GetLayerPixels(new_layers[i]), width, height, (FLOAT_T)width / widgets.output_image_width);
						LayerViewAddLayer(new_layers[i], GetBottomLayer(canvas),
							app->layer_window.view, canvas->num_layer);
						previous_layer = new_layers[i];
						png_datas[i] = widgets.generated_png_data[i];
					}
				}

				AddStableDiffusionHistory(canvas, &data, GetActiveLayer(canvas), new_layers,
					png_datas, widgets.png_data_lengths, widgets.num_generated, plug_in_name);

				ResetLayerView(canvas);

				free(png_datas);
				free(new_layers);
			}
			else
			{
				DRAW_WINDOW *canvas;
				LAYER *previous_layer;
				LAYER *new_layer;
				int width = widgets.output_image_width;
				int height = widgets.output_image_height;

				//	キャンバスを作成
				canvas = app->draw_window[app->window_num] =
					CreateDrawWindow(width, height, 4, app->labels->make_new.name,
					app->widgets->note_book, app->window_num, app);
				app->active_window = app->window_num;
				app->draw_window[app->active_window]->resolution = 100;
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
				canvas->second_back_ground[2] = app->menu_data.second_bg_color[0];
				canvas->second_back_ground[1] = app->menu_data.second_bg_color[1];
				canvas->second_back_ground[0] = app->menu_data.second_bg_color[2];
#else
				canvas->second_back_ground[0] = app->menu_data.second_bg_color[0];
				canvas->second_back_ground[1] = app->menu_data.second_bg_color[1];
				canvas->second_back_ground[2] = app->menu_data.second_bg_color[2];
#endif
				app->window_num++;

				ChangeNavigationDrawWindow(&app->navigation_window, app->draw_window[app->active_window]);

				(void)memcpy(GetLayerPixels(GetBottomLayer(canvas)), widgets.pixels[0], width * 4 * height);
				// アクティブレイヤーの表示
				LayerViewSetActiveLayer(
					canvas->active_layer,
					app->layer_window.view
				);

				for(i=1, previous_layer = GetBottomLayer(canvas); i<widgets.num_generated; i++, previous_layer = new_layer)
				{
					int index = 1;
					char layer_name[1024];

					(void)sprintf(layer_name, "Generated Layer %d", index);
					while(CorrectLayerName(GetBottomLayer(canvas), layer_name) == 0)
					{
						index++;
						(void)sprintf(layer_name, "Generated Layer %d", index);
					}

					new_layer = CreateLayer(0, 0, width, height, 4, TYPE_NORMAL_LAYER, previous_layer,
									GetNextLayer(previous_layer), layer_name, canvas);
					(void)memcpy(GetLayerPixels(new_layer), widgets.pixels[i], width * 4 * height);
					LayerViewAddLayer(new_layer, GetBottomLayer(canvas),
							app->layer_window.view, canvas->num_layer);
				}

				// ウィンドウのタイトルバーを「新規作成」に
				UpdateWindowTitle(app);
		
				// 無効にしていた一部のメニューを有効に
				for(i=0; i<app->menus.num_disable_if_no_open; i++)
				{
					gtk_widget_set_sensitive(app->menus.disable_if_no_open[i], TRUE);
				}
				gtk_widget_set_sensitive(app->layer_window.layer_control.mode, TRUE);
				gtk_widget_set_sensitive(app->layer_window.layer_control.lock_opacity, TRUE);

				ResetLayerView(canvas);
			}
		}

		(void)sprintf(path, "%s/SDXL/setting.ini", app->current_path);
#if GTK_MAJOR_VERSION <= 2
		allocation = dialog->allocation;
#else
		gtk_widget_get_allocation(dialog, &allocation);
#endif
		StableDiffusionWriteInitializeFile(&data, path, allocation.width, allocation.height);
		WriteStableDiffusioniExtentionInitializeFile(&data.extention, path);
	}

	ReleaseStableDiffusionWidget(&widgets);

	gtk_widget_destroy(dialog);

	free(stable_diffusion_path);
	free(control_net_path);
	free(output_path);
	free(input_image_path);
	free(mask_image_path);
	free(script_path);
	free(python_path);

	return 0;
}

#if defined(_MSC_VER)

#ifdef _UNICODE
# if defined _M_IX86
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_IA64
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# else
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
# endif
#endif

#pragma comment(lib, "../KABURAGI.lib")

#if defined(USE_3D_LAYER) && USE_3D_LAYER != 0
# pragma comment(lib, "OpenGL32.lib")
# pragma comment(lib, "GlU32.lib")
# ifdef TEST //_DEBUG
#  pragma comment(lib, "tbb_debug.lib")
#  pragma comment(lib, "tbb_preview_debug.lib")
#  pragma comment(lib, "tbbmalloc_debug.lib")
#  pragma comment(lib, "tbbproxy_debug.lib")
#  pragma comment(lib, "tbbmalloc_proxy_debug.lib")
#  pragma comment(lib, "BulletCollision_vs2008_debug.lib")
#  pragma comment(lib, "BulletDynamics_vs2008_debug.lib")
#  pragma comment(lib, "BulletSoftBody_vs2008_debug.lib")
#  pragma comment(lib, "ConvexDecomposition_vs2008_debug.lib")
#  pragma comment(lib, "LinearMath_vs2008_debug.lib")
#  pragma comment(lib, "OpenGLSupport_vs2008_debug.lib")
# else
#  pragma comment(lib, "../tbb.lib")
#  pragma comment(lib, "../tbb_preview.lib")
#  pragma comment(lib, "../tbbmalloc.lib")
#  pragma comment(lib, "../tbbproxy.lib")
#  pragma comment(lib, "../tbbmalloc_proxy.lib")
#  pragma comment(lib, "../BulletCollision_vs2008.lib")
#  pragma comment(lib, "../BulletDynamics_vs2008.lib")
#  pragma comment(lib, "../BulletSoftBody_vs2008.lib")
#  pragma comment(lib, "../ConvexDecomposition_vs2008.lib")
#  pragma comment(lib, "../LinearMath_vs2008.lib")
#  pragma comment(lib, "../OpenGLSupport_vs2008.lib")
# endif
#endif

# ifndef BUILD64BIT
#  if defined(USE_STATIC_LIB) && USE_STATIC_LIB != 0
#   ifdef _DEBUG
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMTD.lib")
#    pragma comment(lib, "gtk_libsd.lib")
#    pragma comment(lib, "Dnsapi.lib")
#    pragma comment(lib, "ws2_32.lib")
#    pragma comment(lib, "Shlwapi.lib")
#    pragma comment(lib, "imm32.lib")
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "usp10.lib")
cairo_surface_t *
cairo_image_surface_create_from_png (const char	*filename)
{
	return 0;
}
/*
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMTD.lib")
#    pragma comment(lib, "Dnsapi.lib")
#    pragma comment(lib, "ws2_32.lib")
#    pragma comment(lib, "pcre3d.lib")
#    pragma comment(lib, "Shlwapi.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "expat.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "freetype.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-2.0.lib")
#    pragma comment(lib, "./STATIC_LIB/giod.lib")
#    pragma comment(lib, "./STATIC_LIB/glibd.lib")
#    pragma comment(lib, "./STATIC_LIB/gmoduled.lib")
#    pragma comment(lib, "./STATIC_LIB/gobjectd.lib")
#    pragma comment(lib, "./STATIC_LIB/gthreadd.lib")
#    pragma comment(lib, "gtk-win32-2.0.lib")
#    pragma comment(lib, "intl.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "zlib.lib")
*/
#   else
#    pragma comment(lib, "./STATIC_LIB/libatk-1.0.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo-gobject.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo-script-interpreter.a")
#    pragma comment(lib, "./STATIC_LIB/libcharset.a")
#    pragma comment(lib, "./STATIC_LIB/libexpat.a")
#    pragma comment(lib, "./STATIC_LIB/libffi.a")
#    pragma comment(lib, "./STATIC_LIB/libfontconfig.a")
#    pragma comment(lib, "./STATIC_LIB/libfreetype.a")
#    pragma comment(lib, "./STATIC_LIB/libgailutil.a")
#    pragma comment(lib, "./STATIC_LIB/libgdk_pixbuf-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgdk-win32-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgio-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libglib-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgmodule-2.0.a")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-2.0.lib")
#    pragma comment(lib, "intl.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "zlib.lib")
#   endif
#  else
#  ifdef _DEBUG
#   pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#  else
#   if _MSC_VER >= 1600
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#   endif
#  endif
#   if GTK_MAJOR_VERSION <= 2
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../expat.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../freetype.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-2.0.lib")
#    pragma comment(lib, "../gio-2.0.lib")
#    pragma comment(lib, "../glib-2.0.lib")
#    pragma comment(lib, "../gmodule-2.0.lib")
#    pragma comment(lib, "../gobject-2.0.lib")
#    pragma comment(lib, "../gthread-2.0.lib")
#    pragma comment(lib, "../gtk-win32-2.0.lib")
#    pragma comment(lib, "../intl.lib")
#    pragma comment(lib, "../libpng.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    if defined(_M_X64) || defined(_M_IA64)
#     pragma comment(lib, "../zdll.lib")
#    else
#     pragma comment(lib, "../zlib.lib")
#    endif
#   else
#    ifdef _DEBUG
//#     pragma comment(linker, "/NODEFAULTLIB:MSVCRTD")
#    else
#     pragma comment(linker, "/NODEFAULTLIB:MSVCRT")
#    endif

#    if defined(_M_X64) || defined(_M_IA64)
#     pragma comment(lib, "libpng.lib")
#    else
#     pragma comment(lib, "libpng.lib")
#    endif
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-3.0.lib")
#    pragma comment(lib, "gio-2.0.lib")
#    pragma comment(lib, "glib-2.0.lib")
#    pragma comment(lib, "gmodule-2.0.lib")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-3.0.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "libgettextsrc-0-18-2.lib")
#    pragma comment(lib, "libgettextpo-0.lib")
#    pragma comment(lib, "libgettextlib-0-18-2.lib")
#    pragma comment(lib, "libintl-8.lib")

#    pragma comment(lib, "libatk-1.0-0.lib")
#    pragma comment(lib, "libcairo-2.lib")
#    pragma comment(lib, "libcairo-gobject-2.lib")
#    pragma comment(lib, "libcairo-script-interpreter-2.lib")
#    pragma comment(lib, "libcroco-0.6-3.lib")
#    pragma comment(lib, "libffi-6.lib")
#    pragma comment(lib, "libfontconfig-1.lib")
#    pragma comment(lib, "libfreetype-6.lib")
#    pragma comment(lib, "libgailutil-3-0.lib")
#    pragma comment(lib, "libgdk_pixbuf-2.0-0.lib")
#    pragma comment(lib, "libgdk-3-0.lib")
#    pragma comment(lib, "libgio-2.0-0.lib")
#    pragma comment(lib, "libglib-2.0-0.lib")
#    pragma comment(lib, "libgmodule-2.0-0.lib")
#    pragma comment(lib, "libgthread-2.0-0.lib")
#    pragma comment(lib, "libgtk-3-0.lib")
#    pragma comment(lib, "libjasper-1.lib")
#    pragma comment(lib, "libjpeg-9.lib")
#    pragma comment(lib, "liblzma-5.lib")
#    pragma comment(lib, "libpango-1.0-0.lib")
#    pragma comment(lib, "libpangocairo-1.0-0.lib")
#    pragma comment(lib, "libpangoft2-1.0-0.lib")
#    pragma comment(lib, "libpangowin32-1.0-0.lib")
#    pragma comment(lib, "libpixman-1-0.lib")
#    pragma comment(lib, "librsvg-2-2.lib")
#    pragma comment(lib, "libtiff-5.lib")
#    pragma comment(lib, "libxml2-2.lib")
#    pragma comment(lib, "zdll.lib")

#   endif
#  endif
# else
#  ifdef _DEBUG
#   pragma comment(linker, "/NODEFAULTLIB:LIBCMTD")
#  else
//#   pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#  endif
#  if GTK_MAJOR_VERSION <= 2
#   pragma comment(lib, "atk-1.0.lib")
#   pragma comment(lib, "cairo.lib")
#   pragma comment(lib, "expat.lib")
#   pragma comment(lib, "fontconfig.lib")
#   pragma comment(lib, "freetype.lib")
#   pragma comment(lib, "gailutil.lib")
#   pragma comment(lib, "gdk_pixbuf-2.0.lib")
#   pragma comment(lib, "gdk-win32-2.0.lib")
#   pragma comment(lib, "gio-2.0.lib")
#   pragma comment(lib, "glib-2.0.lib")
#   pragma comment(lib, "gmodule-2.0.lib")
#   pragma comment(lib, "gobject-2.0.lib")
#   pragma comment(lib, "gthread-2.0.lib")
#   pragma comment(lib, "gtk-win32-2.0.lib")
#   pragma comment(lib, "intl.lib")
#   pragma comment(lib, "libpng.lib")
#   pragma comment(lib, "pango-1.0.lib")
#   pragma comment(lib, "pangocairo-1.0.lib")
#   pragma comment(lib, "pangoft2-1.0.lib")
#   pragma comment(lib, "pangowin32-1.0.lib")
#   if defined(_M_X64) || defined(_M_IA64)
#    pragma comment(lib, "zdll.lib")
#   else
#    pragma comment(lib, "zlib.lib")
#   endif
#  else
#    pragma comment(lib, "libpng15-15.lib")
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "libz.dll.a")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-3.0.lib")
#    pragma comment(lib, "gio-2.0.lib")
#    pragma comment(lib, "glib-2.0.lib")
#    pragma comment(lib, "gmodule-2.0.lib")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-3.0.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "intl.lib")

#    pragma comment(lib, "libatk-1.0-0.lib")
#    pragma comment(lib, "libcairo.dll.a")
#    pragma comment(lib, "libcairo-gobject.dll.a")
#    pragma comment(lib, "libcairo-script-interpreter.dll.a")
#    pragma comment(lib, "libcroco-0.6.dll.a")
#    pragma comment(lib, "libffi.dll.a")
#    pragma comment(lib, "libfontconfig.dll.a")
#    pragma comment(lib, "libfreetype.dll.a")
#    pragma comment(lib, "libgailutil-3.dll.a")
#    pragma comment(lib, "libgdk_pixbuf-2.0.dll.a")
#    pragma comment(lib, "libgdk-3.dll.a")
#    pragma comment(lib, "libgio-2.0.dll.a")
#    pragma comment(lib, "libglib-2.0.dll.a")
#    pragma comment(lib, "libgmodule-2.0.dll.a")
#    pragma comment(lib, "libgthread-2.0.dll.a")
#    pragma comment(lib, "libgtk-3.dll.a")
#    pragma comment(lib, "libjasper.dll.a")
#    pragma comment(lib, "libjpeg.dll.a")
#    pragma comment(lib, "liblzma.dll.a")
#    pragma comment(lib, "libpango-1.0.dll.a")
#    pragma comment(lib, "libpangocairo-1.0.dll.a")
#    pragma comment(lib, "libpangoft2-1.0.dll.a")
#    pragma comment(lib, "libpangowin32-1.0.dll.a")
#    pragma comment(lib, "libpixman-1.dll.a")
#    pragma comment(lib, "librsvg-2.dll.a")
#    pragma comment(lib, "libtiff.dll.a")
#    pragma comment(lib, "libtiffxx.dll.a")
#    pragma comment(lib, "libxml2.dll.a")
#  endif
# endif
#endif

#ifdef __cplusplus
}
#endif
