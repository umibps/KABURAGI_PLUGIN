#ifndef _INCLUDED_UNSHARP_MASK_H_
#define _INCLUDED_UNSHARP_MASK_H_

#include "../../plug_in.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _UNSHARP_MASK_DATA
{
	int range;
	double rate;
} UNSHARP_MASK_DATA;

extern void InitializeUnsharpMask(UNSHARP_MASK_DATA* mask_data);

extern int UnsharpMask(
	UNSHARP_MASK_DATA* unsharp,
	LAYER* target,
	int (*progress_func)(float rate, void* data),
	void* data
);

extern GtkWidget* UnsharpMaskSettingWidgetNew(UNSHARP_MASK_DATA* unsharp, APPLICATION* app);

#ifdef __cplusplus
}
#endif

#endif	// #ifndef _INCLUDED_UNSHARP_MASK_H_
