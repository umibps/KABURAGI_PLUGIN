#include <stdio.h>
#include <string.h>
#include <io.h>
#include <fcntl.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TIME_TO_SLEEP_PER_LOOP 100

typedef struct _PROCESSOR_DATA
{
	HANDLE stdout_handle;
	HANDLE stderr_handle;
	HANDLE pid;
	int end_thread;
	void (*get_buffer_function)(void* user_data, char* str);
	void (*end_function)(void* user_data);
	void* user_data;
} PROCESSOR_DATA;

DWORD WINAPI CheckPipeAsynchronous(LPVOID parameter)
{
	PROCESSOR_DATA *processor = (PROCESSOR_DATA*)parameter;
	DWORD bytes_read;
	char buffer[4096];
	int first_failed = TRUE;
	int size;

	while(processor->end_thread == FALSE)
	{
		DWORD result;
		result = WaitForSingleObject(processor->pid, TIME_TO_SLEEP_PER_LOOP);
		ReadFile(GetStdHandle(STD_OUTPUT_HANDLE), buffer, sizeof(buffer), &bytes_read, NULL);
		if(bytes_read > 0)
		{
			if(processor->get_buffer_function != NULL)
			{
				processor->get_buffer_function(processor->user_data, (char*)buffer);
			}
		}
		
		ReadFile(GetStdHandle(STD_ERROR_HANDLE), buffer, sizeof(buffer), &bytes_read, NULL);
		if(bytes_read > 0)
		{
			if(processor->get_buffer_function != NULL)
			{
				processor->get_buffer_function(processor->user_data, (char*)buffer);
			}
		}

		// Sleep(TIME_TO_SLEEP_PER_LOOP);
		if(result == WAIT_OBJECT_0 || result == WAIT_ABANDONED)
		{
			break;
		}
		else if(result == WAIT_FAILED)
		{
			if(first_failed)
			{
				WaitForSingleObject(processor->pid, 10000);
				first_failed = FALSE;
			}
			else
			{
				break;
			}
		}
	}

	if(processor->end_function != NULL)
	{
		processor->end_function(processor->user_data);
	}

	free(processor);

	return TRUE;
}

int RunWatchProcess(
	char* command,
	void (*get_buffer_function)(void* user_data, char* str),
	void (*end_function)(void* user_data),
	void* user_data
)
{
#define BUFFER_SIZE 2048
#define R 0
#define W 1
	char application_path[4096], *option;
	STARTUPINFOA start_info = {0};
	PROCESSOR_DATA processor = {0, 0, 0, 0, get_buffer_function, end_function, user_data};
	PROCESSOR_DATA *p_process;
	PROCESS_INFORMATION process_info = {0};
	HANDLE stdout_pipe[2], stderr_pipe[2];
	HANDLE stdout_child_pipe[2], stderr_child_pipe[2];
	HANDLE duplicate_pipe_stdout, duplicate_pipe_stderr;
	HANDLE old_out, old_err;
	HANDLE parent;
	SECURITY_ATTRIBUTES attributes = {0};
	int success;

	parent = GetCurrentProcess();


	old_out = GetStdHandle(STD_OUTPUT_HANDLE);
	old_err = GetStdHandle(STD_ERROR_HANDLE);

	attributes.nLength = sizeof(attributes);
	attributes.bInheritHandle = TRUE;

	if(FALSE == CreatePipe(&stdout_pipe[R], &stdout_pipe[W], &attributes, 0))
	{
		return 1;
	}
	if(FALSE == SetStdHandle(STD_OUTPUT_HANDLE, stdout_pipe[W]))
	{
		return 1;
	}
	if(FALSE == DuplicateHandle(parent, stdout_pipe[R], parent,
				&duplicate_pipe_stdout, 0, FALSE, DUPLICATE_SAME_ACCESS))
	{
		return 0;
	}
	(void)CloseHandle(stdout_pipe[R]);

	if(FALSE == CreatePipe(&stderr_pipe[R], &stderr_pipe[W], &attributes, 0))
	{
		return 1;
	}
	if(FALSE == SetStdHandle(STD_OUTPUT_HANDLE, stderr_pipe[W]))
	{
		return 1;
	}
	if(FALSE == DuplicateHandle(parent, stderr_pipe[R], parent,
				&duplicate_pipe_stderr, 0, FALSE, DUPLICATE_SAME_ACCESS))
	{
		return 0;
	}
	(void)CloseHandle(stderr_pipe[R]);

	start_info.cb = sizeof(start_info);
	processor.stdout_handle = start_info.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
	processor.stderr_handle = start_info.hStdError = GetStdHandle(STD_ERROR_HANDLE);
	if(CreateProcessA(NULL, command, NULL, NULL, TRUE, 0,
			NULL, NULL, &start_info, &process_info))
	{
		p_process = (PROCESSOR_DATA*)malloc(sizeof(PROCESSOR_DATA));
		processor.pid = process_info.hProcess;
		SetStdHandle(STD_OUTPUT_HANDLE, old_out);
		SetStdHandle(STD_ERROR_HANDLE, old_err);
		*p_process = processor;

		CreateThread(NULL, 0, CheckPipeAsynchronous, p_process, 0, NULL);

		//WaitForSingleObject(processor.pid, INFINITE);
		//p_process->end_thread = TRUE;

		//(void)CloseHandle(process_info.hProcess);
	}

	return 0;
}

#ifdef __cplusplus
}
#endif
