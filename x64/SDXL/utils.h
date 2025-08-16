#ifndef _INCLUDED_STABLE_DIFFUSION_UTILS_H_
#define _INCLUDED_STABLE_DIFFUSION_UTILS_H_

#include "../../plug_in.h"

#define MAX_ARGUMENTS 300
typedef struct _ARGUMENTS
{
	char *arguments[MAX_ARGUMENTS];
	int num_arguments;
} ARGUMENTS;

#define MAX_ENVIRONMENTS 8
typedef struct _ENVIRONMENTS
{
	char *environments[MAX_ENVIRONMENTS];
	int num_environments;
} ENVIRONMENTS;

enum _ePIPE_OUT_NAMES
{
	PIPE_OUT_STDOUT,
	PIPE_OUT_STDERR,
	NUM_PIPE_OUT
};

#define WATCH_STD_OUT_MAX_INFO 256
typedef struct _WATCH_STD_OUT
{
	GtkWidget *text_view;
	/*
	GMutex *update_mutex;
	GCond *update_condition;
	GCond *fget_condition;
	GMutex *mutex_to_watch, *fget_mutex;
	GThread *watch_thread;
	GMainLoop *subprocess_loop;
	*/

	void (*stdout_callback)(char* text, void* data);
	void *stdout_data;
	void (*stderror_callback)(char* text, void* data);
	void *stderror_data;

	char **arguments;
	char **environments;
	char *info[WATCH_STD_OUT_MAX_INFO];

	GPid process_id;
	GIOChannel *stdout_channel;
	GIOChannel *stderror_channel;
	int stdout_id;
	int stderror_id;

	int thread_time;
	int thread_started;
	int thread_end;
	unsigned int timer_id;
} WATCH_STD_OUT;

static INLINE void ChangeBackSlash_to_Slash(char* str)
{
	char *p = str;
	while(*p != '\0')
	{
		if(*p == '\\')
		{
			*p = '/';
		}
		p++;
	}
}

#ifdef __cplusplus
extern "C" {
#endif

extern void ScaleImage(
	uint8* input_pixel,
	int input_width,
	int input_height,
	uint8* output_pixel,
	int output_width,
	int output_height,
	FLOAT_T scale
);

extern void UpdateInputImage(void* data);

extern void InitializeArguments(ARGUMENTS* arguments);
extern int AddArgument(ARGUMENTS* arguments, const char* add);
extern void ReleaseArguments(ARGUMENTS* arguments);

extern void InitializePythonEnvironments(
	ENVIRONMENTS* environments,
	const char* python_path,
	const char* scripts_path
);
extern void ReleasePythonEnvironments(ENVIRONMENTS* environments);

extern void InitializeWatchStdOut(
	WATCH_STD_OUT* watcher,
	GtkWidget* text_view,
	char** arguments,
	char** environments,
	void (*stdout_callback)(char*, void*),
	void* stdout_data,
	void (*stderror_callback)(char*, void*),
	void* stderror_data
);
extern void ReleaseWatchStdOut(WATCH_STD_OUT* watcher);
extern void WatcherStartCommand(
	WATCH_STD_OUT* watcher,
	const char* working_directory,
	void* data
);
extern void WatcherRun(WATCH_STD_OUT* watcher);

extern void DeleteLineFieldCode(char* target);

extern void CountOutputFiles(const char* path, int* count);

extern void AddTextToView(GtkWidget* text_view, const char* text);

#ifdef __cplusplus
}
#endif

#endif	/* _INCLUDED_STABLE_DIFFUSION_UTILS_H_ */
