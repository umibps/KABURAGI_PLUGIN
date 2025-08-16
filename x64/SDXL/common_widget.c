#include "../../application.h"
#include "common_widget.h"

#ifdef __cplusplus
extern "C" {
#endif

void InitializeLayerSelector(GtkWidget* selector, void* canvas)
{
	LAYER *layer;
	LAYER *active_layer;
	int index = 0;
	int active_index = 0;

	if(canvas == NULL)
	{
		return;
	}
	layer = GetTopLayer((DRAW_WINDOW*)canvas);
	active_layer = GetActiveLayer((DRAW_WINDOW*)canvas);
	while(layer != NULL)
	{
#if GTK_MAJOR_VERSION <= 2
		gtk_combo_box_append_text(GTK_COMBO_BOX(selector), GetLayerName(layer));
#else
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(selector), GetLayerName(layer));
#endif
		if(layer == active_layer)
		{
			active_index = index;
		}
		index++;
		layer = GetPreviousLayer(layer);
	}

	gtk_combo_box_set_active(GTK_COMBO_BOX(selector), active_index);
}

#ifdef __cplusplus
}
#endif
