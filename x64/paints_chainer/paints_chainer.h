#ifndef _INCLUDED_PAINTS_CHAINER_H_
#define _INCLUDED_PAINTS_CHAINER_H_

#include <gtk/gtk.h>
#include "../../application.h"

typedef struct _PLUG_IN_VALUES
{
	DRAW_WINDOW *target_canvas;
	LAYER *line_layer;
	LAYER *reference_layer;
	unsigned char *result;
	int line_layer_is_canvas;
	int maximum_size;
} PLUG_IN_VALUES;

#endif	// #ifndef _INCLUDED_PAINTS_CHAINER_H_
