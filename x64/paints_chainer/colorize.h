#ifndef _INCLUDED_COLORIZE_H_
#define _INCLUDED_COLORIZE_H_

#include "paints_chainer.h"

#ifdef __cplusplus
extern "C" {
#endif

extern int Colorize(
	PLUG_IN_VALUES* value,
	const char* python_path,
	const char* paints_chainer_path,
	void (*error_message_func)(const char* utf8_message, void* error_message_data),
	void* error_message_data
);

extern void ColorizeErrorMessage(
	void (*error_message_func)(const char* utf8_message, void* error_message_data),
	void* error_message_data
);

#ifdef __cplusplus
}
#endif

#endif	// #ifndef _INCLUDED_COLORIZE_H_
