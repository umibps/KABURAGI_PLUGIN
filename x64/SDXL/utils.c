// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stable_diffusion.h"
#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_MSC_VER) && _MSC_VER <= 1500
# define popen _popen
# define pclose _pclose
#endif

#define TIME_TO_SLEEP_PER_LOOP 100

void ScaleImage(
	uint8* input_pixel,
	int input_width,
	int input_height,
	uint8* output_pixel,
	int output_width,
	int output_height,
	FLOAT_T scale
)
{
	cairo_t *cairo_p;
	cairo_surface_t *in_surface, *out_surface;
	cairo_pattern_t *pattern;
	cairo_matrix_t matrix;
	int in_stride = input_width * 4, out_stride = output_width * 4;

	in_surface = cairo_image_surface_create_for_data(input_pixel, CAIRO_FORMAT_ARGB32,
		input_width, input_height, in_stride);
	out_surface = cairo_image_surface_create_for_data(output_pixel, CAIRO_FORMAT_ARGB32,
		output_width, output_height, out_stride);
	cairo_p = cairo_create(out_surface);
	cairo_matrix_init_scale(&matrix, 1.0 / scale, 1.0 / scale);
	cairo_set_operator(cairo_p, CAIRO_OPERATOR_OVER);
	pattern = cairo_pattern_create_for_surface(in_surface);
	cairo_pattern_set_matrix(pattern, &matrix);
	cairo_set_source(cairo_p, pattern);
	cairo_set_matrix(cairo_p, &matrix);
	cairo_paint(cairo_p);
	cairo_destroy(cairo_p);
	cairo_pattern_destroy(pattern);
	cairo_surface_destroy(out_surface);
	cairo_surface_destroy(in_surface);
}

void ScaleMask(
	uint8* input_mask,
	int input_width,
	int input_height,
	int input_stride,
	uint8* output_pixel,
	int output_width,
	int output_height,
	FLOAT_T scale
)
{
	cairo_t *cairo_p;
	cairo_surface_t *in_surface, *out_surface;
	cairo_pattern_t *pattern;
	cairo_matrix_t matrix;
	uint8 *temp_pixel, *temp_src;
	int in_stride = input_width * 4, out_stride = output_width * 4;
	int stride = output_width;
	int i, j;

	stride += (4 - (stride % 4)) % 4;

	temp_pixel = (uint8*)malloc(output_width * 4 * output_height);
	temp_src = (uint8*)malloc(input_width * 4 * input_height);

	for(i=0; i<input_stride * input_height; i++)
	{
		temp_src[i*4+0] = input_mask[i];
		temp_src[i*4+1] = input_mask[i];
		temp_src[i*4+2] = input_mask[i];
		temp_src[i*4+3] = input_mask[i];
	}

	in_surface = cairo_image_surface_create_for_data(temp_src, CAIRO_FORMAT_ARGB32,
		input_width, input_height, in_stride);
	out_surface = cairo_image_surface_create_for_data(temp_pixel, CAIRO_FORMAT_ARGB32,
		output_width, output_height, out_stride);
	cairo_p = cairo_create(out_surface);
	cairo_matrix_init_scale(&matrix, 1.0 / scale, 1.0 / scale);
	cairo_set_operator(cairo_p, CAIRO_OPERATOR_SOURCE);
	pattern = cairo_pattern_create_for_surface(in_surface);
	cairo_pattern_set_matrix(pattern, &matrix);
	cairo_set_source(cairo_p, pattern);
	cairo_set_matrix(cairo_p, &matrix);
	cairo_paint(cairo_p);
	cairo_destroy(cairo_p);
	cairo_pattern_destroy(pattern);
	cairo_surface_destroy(out_surface);
	cairo_surface_destroy(in_surface);

	for(i=0; i<output_height; i++)
	{
		for(j=0; j<output_width; j++)
		{
			output_pixel[i*stride + j] = temp_pixel[out_stride*i + j*4 + 3];
		}
	}

	free(temp_src);
	free(temp_pixel);
}

void UpdateInputImage(void* data_pointer)
{
	STABLE_DIFFUSION_PLUGIN_DATA *data = (STABLE_DIFFUSION_PLUGIN_DATA*)data_pointer;
	DRAW_WINDOW *canvas = GetActiveDrawWindow(data->app);
	int image_width, image_height;
	int image_size;
	FLOAT_T image_scale;
	FLOAT_T scale_w, scale_h;
	uint8 *temp_pixels = NULL;

	LAYER *source = NULL, *select = NULL;
	uint8 pixel_data[4] = {0, 0, 0, 0xFF};
	cairo_surface_t *draw_surface, *source_surface;
	cairo_t *cairo_p;
	int32 pixel_data_size;
	int i;

	if(data->device == STABLE_DIFFUSION_DEVICE_DIRECT_MACHINE_LEARNING)
	{
		if(data->image_size > STABLE_DIFFUSION_MAX_IMAGE_SIZE)
		{
			image_size = STABLE_DIFFUSION_MAX_IMAGE_SIZE;
		}
		else
		{
			image_size = data->image_size;
		}
	}
	else
	{
		image_size = data->image_size;
	}

	if(canvas != NULL)
	{
		if(canvas->width > data->image_size || canvas->height > data->image_size)
		{
			scale_w = (FLOAT_T)data->image_size / canvas->width;
			scale_h = (FLOAT_T)data->image_size / canvas->height;
			image_scale = (scale_w < scale_h) ? scale_w : scale_h;
			image_width = (int)(GetDrawWindowWidth(canvas) * image_scale + 0.1);
			image_height = (int)(GetDrawWindowHeight(canvas) * image_scale + 0.1);
		}
		else
		{
			image_width = canvas->width,	image_height = canvas->height;
			image_scale = 1;
		}
		data->image_width = image_width;
		data->image_height = image_height;
		data->image_size = image_size;
		data->mask_stride = image_width;
		data->mask_stride += (4 - (data->mask_stride % 4)) % 4;

		if(data->input_pixels == NULL)
		{
			data->input_pixels = (uint8*)malloc(image_width * 4 * image_height);
			data->mask_pixels = (uint8*)malloc(data->mask_stride * image_height);
		}
		else
		{
			data->input_pixels = (uint8*)realloc(data->input_pixels, image_width * 4 * image_height);
			data->mask_pixels = (uint8*)realloc(data->mask_pixels, data->mask_stride * image_height);
		}
		source = data->input_layer;

		pixel_data_size = GetLayerWidth(source) * 4 * GetLayerHeight(source);
		temp_pixels = (uint8*)malloc(pixel_data_size);
		GetCanvasBackGroundColor(canvas, pixel_data);
		for(i=0; i<GetLayerWidth(source)*GetLayerHeight(source); i++)
		{
			temp_pixels[i*4+0] = pixel_data[0];
			temp_pixels[i*4+1] = pixel_data[1];
			temp_pixels[i*4+2] = pixel_data[2];
			temp_pixels[i*4+3] = pixel_data[3];
		}
		draw_surface = cairo_image_surface_create_for_data(temp_pixels, CAIRO_FORMAT_ARGB32,
			GetLayerWidth(source), GetLayerHeight(source), GetLayerWidth(source) * 4);
		source_surface = cairo_image_surface_create_for_data(GetLayerPixels(source), CAIRO_FORMAT_ARGB32,
			GetLayerWidth(source), GetLayerHeight(source), GetLayerWidth(source) * 4);
		cairo_p = cairo_create(draw_surface);
		cairo_set_source_surface(cairo_p, source_surface, 0, 0);
		cairo_paint(cairo_p);
		cairo_destroy(cairo_p);
		cairo_surface_destroy(draw_surface);
		cairo_surface_destroy(source_surface);

		ScaleImage(temp_pixels, GetLayerWidth(source), GetLayerHeight(source),
			data->input_pixels, image_width, image_height, image_scale);

		select = GetSelectionArea(canvas);
		ScaleMask(GetLayerPixels(select), GetLayerWidth(select), GetLayerHeight(select), GetLayerWidth(select),
			data->mask_pixels, image_width, image_height, image_scale);
	}

	free(temp_pixels);
}

void InitializeArguments(ARGUMENTS* arguments)
{
	(void)memset(arguments, 0, sizeof(*arguments));
}

int AddArgument(ARGUMENTS* arguments, const char* add)
{
	if(arguments->num_arguments < MAX_ARGUMENTS - 1)
	{
		arguments->arguments[arguments->num_arguments] = strdup(add);
		arguments->num_arguments++;
	}
	else
	{
		return FALSE;
	}
	return TRUE;
}

void ReleaseArguments(ARGUMENTS* arguments)
{
	int index = 0;
	while(arguments->arguments[index] != NULL)
	{
		free(arguments->arguments[index]);
		arguments->arguments[index] = NULL;
	}
	arguments->num_arguments = 0;
}

void InitializePythonEnvironments(
	ENVIRONMENTS* environments,
	const char* python_path,
	const char* scripts_path
)
{
	char path[8192];
	char *current_environment;
	(void)sprintf(path, "PYTHONPATH=%s;%s\\Lib;%s\\Lib\\site-packages;%s;%s\\python310.zip;%s",
							python_path, python_path, python_path, python_path, python_path, scripts_path);
	ChangeBackSlash_to_Slash(path);
	environments->environments[0] = strdup(path);
	(void)sprintf(path, "PYTHONHOME=%s\\python310.zip", python_path);
	ChangeBackSlash_to_Slash(path);
	environments->environments[1] = strdup(path);
	current_environment = getenv("HOMEPATH");
	(void)sprintf(path, "HOMEPATH=%s", current_environment);
	environments->environments[2] = strdup(path);
	environments->environments[3] = NULL;
	environments->num_environments = 3;
}

void ReleasePythonEnvironments(ENVIRONMENTS* environments)
{
	free(environments->environments[0]);
	free(environments->environments[1]);
	environments->num_environments = 0;
}

void InitializeWatchStdOut(
	WATCH_STD_OUT* watcher,
	GtkWidget* text_view,
	char** arguments,
	char** environments,
	void (*stdout_callback)(char*, void*),
	void* stdout_data,
	void (*stderror_callback)(char*, void*),
	void* stderror_data
)
{
	(void)memset(watcher, 0, sizeof(*watcher));
	watcher->text_view = text_view;
	watcher->arguments = arguments;
	watcher->environments = environments;

	watcher->stdout_callback = stdout_callback;
	watcher->stdout_data = stdout_data;
	watcher->stderror_callback = stderror_callback;
	watcher->stderror_data = stderror_data;
}

void ReleaseWatchStdOut(WATCH_STD_OUT* watcher)
{
	int i;

	for(i=0; i<sizeof(watcher->info) / sizeof(*watcher->info); i++)
	{
		free(watcher->info[i]);
	}
	(void)g_source_remove_by_user_data(watcher);
}

int UpdateWatcher(WATCH_STD_OUT* watcher)
{
	if(watcher->info != NULL && watcher->text_view != NULL)
	{
		int redraw = FALSE;
		int i;

		for(i=0; i<sizeof(watcher->info)/sizeof(*watcher->info); i++)
		{
			if(watcher->info[i] != NULL)
			{
				GtkTextBuffer *text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(watcher->text_view));
				GtkTextIter end_iter;
				gtk_text_buffer_get_end_iter(text_buffer, &end_iter);
				gtk_text_buffer_insert(text_buffer, &end_iter, watcher->info[i], -1);
				gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(watcher->text_view), &end_iter, 0, TRUE, 0.0, 0.5);
				g_free(watcher->info[i]);
				watcher->info[i] = NULL;
				redraw = TRUE;
			}
		}
		if(redraw)
		{
			// gtk_widget_send_expose(watcher->text_view, gdk_event_get());
			gdk_window_process_updates(watcher->text_view->window, TRUE);
		}
	}

	watcher->timer_id = 0;
	return FALSE;
}

#if !defined(_MSC_VER)
int Pipe2Open(const char *command, FILE **fp, int* end_flag)
{
	int fdout[2], fderr[2];
	int pid;

	if(pipe(fdout) < 0)
	{
		return 1;
	}
	if(pipe(fderr) < 0)
	{
		close(fdout[0]); close(fdout[1]);
		return 1;
	}

	pid = spawnl(P_NOWAIT, command, NULL);
    if(pid < 0)
	{  // error
		close(fdout[0]); close(fdout[1]);
		close(fderr[0]); close(fderr[1]);
		return 1;
    }
	else
	{  // child
		(void)dup2(fdout[1], fileno(stdout));
		(void)close(fdout[1]); close(fdout[0]);
		(void)dup2(fderr[1], fileno(stderr));
		(void)close(fderr[1]); close(fderr[0]);
		*end_flag = TRUE;
		_exit(0);
    }
	// parent
	fp[PIPE_OUT_STDOUT] = fdopen(fdout[0], "r");
	(void)close(fdout[1]);
	fp[PIPE_OUT_STDERR] = fdopen(fderr[0], "r");
	(void)close(fderr[1]);
	return 0;
}

int Pipe2Close(FILE **fp)
{
    (void)fclose(fp[PIPE_OUT_STDOUT]);
    (void)fclose(fp[PIPE_OUT_STDERR]);
    return 0;
}
#endif

void WatcherAddTextViewer(WATCH_STD_OUT* watcher, const char* info)
{
	if(watcher->thread_end == FALSE)
	{
		int i;

		for(i=0; i<sizeof(watcher->info)/sizeof(*watcher->info); i++)
		{
			if(watcher->info[i] == NULL)
			{
				watcher->info[i] = g_strdup(info);
				//(void)g_timeout_add_full(G_PRIORITY_DEFAULT, TIME_TO_SLEEP_PER_LOOP,
				//			(GSourceFunc)UpdateWatcher(watcher), watcher, NULL);
				UpdateWatcher(watcher);
				break;
			}
		}
	}
}

#define INTERVAL (500)
#define START_WAIT (1000)

static gboolean StdoutWatchCallback(GIOChannel* channel, GIOCondition condition, WATCH_STD_OUT* watcher)
{
	gchar *text = NULL;
	gsize size = 0;
	GError *error = NULL;
	int break_flag;

	if(condition & G_IO_HUP)
	{
		g_usleep(INTERVAL);
		break_flag = FALSE;
		while(break_flag == FALSE)
		{
			text = NULL;
			g_io_channel_read_line(channel, &text, &size, NULL, &error);
			if(text == NULL)
			{
				break_flag = TRUE;

				{
					char *error_text;
					while(1)
					{
						g_io_channel_read_line(watcher->stderror_channel, &error_text, &size, NULL, &error);
						if(error_text == NULL)
						{
							break;
						}
						if(error == NULL)
						{
							if(watcher->stderror_callback != NULL)
							{
								watcher->stderror_callback(error_text, watcher->stderror_data);
							}
							else
							{
								WatcherAddTextViewer(watcher, error_text);
							}
							g_free(error_text);
						}
						else
						{
							if(watcher->stderror_callback != NULL)
							{
								watcher->stderror_callback(error->message, watcher->stderror_data);
							}
							else
							{
								WatcherAddTextViewer(watcher, error->message);
							}
							g_error_free(error);
							error = NULL;
						}
					}
				}
			}
			else if(error == NULL)
			{
				if(watcher->stdout_callback != NULL)
				{
					watcher->stdout_callback(text, watcher->stdout_data);
				}
				else
				{
					WatcherAddTextViewer(watcher, text);
				}
				g_free(text);
			}
			else
			{
				if(watcher->stderror_callback != NULL)
				{
					watcher->stderror_callback(error->message, watcher->stderror_data);
				}
				else
				{
					WatcherAddTextViewer(watcher, error->message);
				}
				g_error_free(error);
				error = NULL;
			}
		}
		g_usleep(TIME_TO_SLEEP_PER_LOOP);
		watcher->thread_end = TRUE;
		g_io_channel_unref(channel);
		return FALSE;
	}

	error = NULL;
	g_io_channel_read_line(channel, &text, &size, NULL, &error);
	if(text != NULL && error == NULL)
	{
		if(watcher->stdout_callback != NULL)
		{
			watcher->stdout_callback(text, watcher->stdout_data);
		}
		else
		{
			WatcherAddTextViewer(watcher, text);
		}
		g_free(text);
	}
	else if(error != NULL)
	{
		if(watcher->stderror_callback != NULL)
		{
			watcher->stderror_callback(error->message, watcher->stderror_data);
		}
		else
		{
			WatcherAddTextViewer(watcher, error->message);
		}
		g_error_free(error);
		error = NULL;
	}
	return TRUE;
}

static gboolean StderrorWatchCallback(GIOChannel* channel, GIOCondition condition, WATCH_STD_OUT* watcher)
{
	gchar *text = NULL;
	gsize size = 0;
	GError *error = NULL;
	int break_flag;

	if(condition & G_IO_HUP)
	{
		g_usleep(INTERVAL);
		break_flag = FALSE;
		while(break_flag == FALSE)
		{
			text = NULL;
			g_io_channel_read_line(channel, &text, &size, NULL, &error);
			if(text == NULL)
			{
				break_flag = TRUE;

				{
					char *out_text;
					while(1)
					{
						g_io_channel_read_line(watcher->stderror_channel, &out_text, &size, NULL, &error);
						if(error == NULL)
						{
							if(out_text == NULL)
							{
								break;
							}
							if(watcher->stdout_callback != NULL)
							{
								watcher->stdout_callback(out_text, watcher->stdout_data);
							}
							else
							{
								WatcherAddTextViewer(watcher, out_text);
							}
							WatcherAddTextViewer(watcher, out_text);
						}
						else
						{
							if(watcher->stderror_callback != NULL)
							{
								watcher->stderror_callback(error->message, watcher->stderror_data);
							}
							else
							{
								WatcherAddTextViewer(watcher, error->message);
							}
							g_error_free(error);
							error = NULL;
						}
					}
				}
			}
			else if(error == NULL)
			{
				if(watcher->stderror_callback != NULL)
				{
					watcher->stderror_callback(text, watcher->stderror_data);
				}
				else
				{
					WatcherAddTextViewer(watcher, text);
				}
				g_free(text);
			}
			else
			{
				if(watcher->stderror_callback != NULL)
				{
					watcher->stderror_callback(error->message, watcher->stderror_data);
				}
				else
				{
					WatcherAddTextViewer(watcher, error->message);
				}
				g_error_free(error);
				error = NULL;
			}
		}
		g_usleep(TIME_TO_SLEEP_PER_LOOP);
		watcher->thread_end = TRUE;
		g_io_channel_unref(channel);
		return FALSE;
	}

	error = NULL;
	g_io_channel_read_line(channel, &text, &size, NULL, &error);
	if(text != NULL && error == NULL)
	{
		if(watcher->stderror_callback != NULL)
		{
			watcher->stderror_callback(text, watcher->stderror_data);
		}
		else
		{
			WatcherAddTextViewer(watcher, text);
		}
		g_free(text);
	}
	return TRUE;
}

static void ChildProcessFinishCallback(GPid process_id, gint status, WATCH_STD_OUT* watcher)
{
	watcher->thread_end = TRUE;
	g_spawn_close_pid(process_id);
}

void WatcherStartCommand(
	WATCH_STD_OUT* watcher,
	const char* working_directory,
	void* data
)
{
	GIOChannel *stdout_channel, *stderror_channel;
	GError *error = NULL;
	int result;

	result = g_spawn_async_with_pipes(working_directory, watcher->arguments, watcher->environments, G_SPAWN_LEAVE_DESCRIPTORS_OPEN | G_SPAWN_SEARCH_PATH,
		NULL, NULL, &watcher->process_id, NULL, &watcher->stdout_id, &watcher->stderror_id, &error);
	if(error != NULL)
	{
		return;
	}
	watcher->stdout_channel = stdout_channel = g_io_channel_unix_new(watcher->stdout_id);
	watcher->stderror_channel = stderror_channel = g_io_channel_unix_new(watcher->stderror_id);

	(void)g_io_add_watch(stdout_channel, G_IO_IN | G_IO_HUP, (GIOFunc)StdoutWatchCallback, watcher);
	(void)g_io_add_watch(stderror_channel, G_IO_IN | G_IO_HUP, (GIOFunc)StderrorWatchCallback, watcher);
	(void)g_child_watch_add(watcher->process_id, (GChildWatchFunc)ChildProcessFinishCallback, watcher);
}

void WatcherRun(WATCH_STD_OUT* watcher)
{
#define TIME_TO_SLEEP_PER_LOOP 100
	g_usleep(TIME_TO_SLEEP_PER_LOOP);
}

void DeleteLineFieldCode(char* target)
{
	char *temp, *pointer;
	char *copy, *src, *next;

	temp = strdup(target);

	pointer = target;
	copy = temp;
	while(*pointer != '\0')
	{
		next = g_utf8_next_char(pointer);
		if(*next != '\0')
		{
			if(*next != '\n' && *next != '\r')
			{
				src = pointer;
				while(src < next)
				{
					*copy = *src;
					src++, copy++;
				}
			}
		}
		else
		{
			src = pointer;
			while(src < next)
			{
				*copy = *src;
				src++, copy++;
			}
			*copy = '\0';
		}
		pointer = next;
	}

	(void)strcpy(target, temp);
	free(temp);
}

void CountOutputFiles(const char* path, int* count)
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
			CountOutputFiles(sub_path, count);
		}
		else
		{
			(*count)++;
		}
	}
	g_dir_close(directory);
}

void AddTextToView(GtkWidget* text_view, const char* text)
{
	GtkTextBuffer *buffer;
	GtkTextIter iteration;

	buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
	if(buffer == NULL)
	{
		return;
	}

	gtk_text_buffer_get_end_iter(buffer, &iteration);
	gtk_text_buffer_insert(buffer, &iteration, text, -1);
}

#ifdef __cplusplus
}
#endif
