// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include <zlib.h>
#include <libintl.h>
#include "../../plug_in.h"
#include "../../image_read_write.h"
#include "../../display.h"
#include "../../utils.h"
#include "../../memory_stream.h"
#include "../../gui/GTK/gtk_widgets.h"

#define _(STR) gettext(STR)

typedef enum _eCOMIC_FRAME_FLAGS
{
	COMIC_FRAME_FLAG_RIGHT_FIX = 0x0001,
	COMIC_FRAME_FLAG_LEFT_FIX = 0x0002,
	COMIC_FRAME_FLAG_TOP_FIX = 0x0004,
	COMIC_FRAME_FLAG_BOTTOM_FIX = 0x0008,
	COMIC_FRAME_FLAG_WIDTH_FIX = 0x0010,
	COMIC_FRAME_FLAG_HEIGHT_FIX = 0x0020,
	COMIC_FRAME_FLAG_VISIBLE = 0x0040,
	COMIC_FRAME_FLAG_SYNC_WIDTH_WITH_UPPER = 0x0080,
	COMIC_FRAME_FLAG_SYNC_WIDTH_WITH_UNDER = 0x0100,
	COMIC_FRAME_FLAG_SYNC_HEIGHT_WITH_RIGHT = 0x0200,
	COMIC_FRAME_FLAG_SYNC_HEIGHT_WITH_LEFT = 0x0400,
	COMIC_FRAME_FLAG_FILL_OUT = 0x0800,
	COMIC_FRAME_FLAG_X_MOVED = 0x1000,
	COMIC_FRAME_FLAG_Y_MOVED = 0x2000,
	COMIC_FRAME_FLAG_INVISIBLE = 0x04000,
	COMIC_FRAME_FLAG_NO_LINE =~ 0x08000
} eCOMIC_FRAME_FLAGS;

typedef enum _eCOMIC_FRAME_TYPE
{
	COMIC_FRAME_TYPE_SINGLE,
	COMIC_FRAME_TYPE_MERGED
} eCOMIC_FRAME_TYPE;

typedef enum _eCOMIC_FRAME_MERGE_TARGET
{
	COMIC_FRAME_MERGE_TARGET_LEFT,
	COMIC_FRAME_MERGE_TARGET_RIGHT,
	COMIC_FRAME_MERGE_TARGET_UPPER,
	COMIC_FRAME_MERGE_TARGET_UNDER
} eCOMIC_FRAME_MERGE_TARGET;

typedef enum _eCOMIC_FRAME_POINT_INDEX
{
	COMIC_FRAME_POINT_INDEX_LEFT_UPPER,
	COMIC_FRAME_POINT_INDEX_LEFT_UNDER,
	COMIC_FRAME_POINT_INDEX_RIGHT_UNDER,
	COMIC_FRAME_POINT_INDEX_RIGHT_UPPER
} eCOMIC_FRAME_POINT_INDEX;

typedef struct _COMIC_FRAME_POINT
{
	FLOAT_T point[2];
	struct _COMIC_FRAME_POINT *x_link[4];
	struct _COMIC_FRAME_POINT *y_link[4];
	uint32 flags;
} COMIC_FRAME_POINT;

typedef struct _COMIC_FRAME
{
	eCOMIC_FRAME_TYPE type;
	struct _COMIC_FRAME *left, *right, *upper, *under;
	COMIC_FRAME_POINT points[4];
	FLOAT_T width, height;
	struct _MERGED_COMIC_FRAME *merged;
	uint32 flags;
} COMIC_FRAME;

typedef struct _MERGED_COMIC_FRAME
{
	eCOMIC_FRAME_TYPE type;
	struct _COMIC_FRAME *left, *right, *upper, *under;
	POINTER_ARRAY *merged;
	STRUCT_ARRAY *points;
	uint32 flags;
} MERGED_COMIC_FRAME;

typedef struct _COMIC_FRAMES
{
	int raws, columns;
	int num_frames;
	COMIC_FRAME *frames;
	FLOAT_T line_width;
	uint8 fill_color[4];
	uint8 line_color[4];
	uint32 flags;
} COMIC_FRAMES;

typedef struct _COMIC_FRAME_WIDGET
{
	COMIC_FRAMES frames;
	COMIC_FRAME *selected_frame;
	COMIC_FRAME_POINT *selected_point;
	COMIC_FRAME *pointed_frame;
	COMIC_FRAME_POINT *pointed_point;
	GtkWidget *drawing_area;
	uint8 *back_ground_image;
	cairo_surface_t *back_ground_surface;
	int back_ground_width, back_ground_height;
	int x_margin, y_margin;
	FLOAT_T back_ground_zoom_rate;
} COMIC_FRAME_WIDGET;

#define BACK_GROUND_COLOR 0x888888FF
#define SELECTED_COLOR 0xFF333388
#define SELECT_DISTANCE 5
#define DEFAULT_COMIC_FRAME_RAWS 4
#define DEFAULT_COMIC_FRAME_COLUMNS 2

void InitializeCoimcFrame(
	COMIC_FRAMES* frames,
	int raws,
	int columns,
	FLOAT_T width,
	FLOAT_T height,
	FLOAT_T x_margine,
	FLOAT_T y_margine,
	FLOAT_T cells_distance_x,
	FLOAT_T cells_distance_y
)
{
	COMIC_FRAME *target;
	FLOAT_T cell_width, cell_height;
	FLOAT_T x, y;
	int i, j;

	(void)memset(frames, 0, sizeof(*frames));

	cell_width = (width - x_margine * 2 - (columns - 1) * cells_distance_x) / columns;
	cell_height = (height - y_margine * 2 - (raws - 1) * cells_distance_y) / raws;

	frames->raws = raws;
	frames->columns = columns;
	frames->num_frames = raws*columns;
	frames->frames = (COMIC_FRAME*)calloc(sizeof(*frames->frames), frames->num_frames);
	for(i=0, y=y_margine; i<raws; i++, y+=cells_distance_y+cell_height)
	{
		for(j=0, x=x_margine; j<columns; j++, x+=cells_distance_x+cell_width)
		{
			target = &frames->frames[i*columns+j];
			target->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER].point[0] = x;
			target->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER].point[1] = y;
			if(j > 0)
			{
				target->points[0].x_link[0] = &frames->frames[i*columns+(j-1)].points[3];
				target->left = &frames->frames[i*columns+(j-1)];
			}
			if(i > 0)
			{
				target->points[0].y_link[0] = &frames->frames[(i-1)*columns+j].points[1];
				target->upper = &frames->frames[(i-1)*columns+j];
			}
			target->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER].point[0] = x;
			target->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER].point[1] = y+cell_height;
			if(j > 0)
			{
				target->points[1].x_link[0] = &frames->frames[i*columns+(j-1)].points[2];
			}
			if(i < raws - 1)
			{
				target->points[1].y_link[0] = &frames->frames[(i+1)*columns+j].points[0];
				target->under = &frames->frames[(i+1)*columns+j];
			}
			target->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER].point[0] = x+cell_width;
			target->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER].point[1] = y+cell_height;
			if(j < columns - 1)
			{
				target->points[2].x_link[0] = &frames->frames[i*columns+(j+1)].points[1];
				target->right = &frames->frames[i*columns+(j+1)];
			}
			if(i < raws - 1)
			{
				target->points[2].y_link[0] = &frames->frames[(i+1)*columns+j].points[3];
			}
			target->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER].point[0] = x+cell_width;
			target->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER].point[1] = y;
			if(j < columns - 1)
			{
				target->points[3].x_link[0] = &frames->frames[i*columns+(j+1)].points[0];
			}
			if(i > 0)
			{
				target->points[3].y_link[0] = &frames->frames[(i-1)*columns+j].points[2];
			}
		}
	}

	frames->line_color[3] = 0xFF;

	frames->fill_color[0] = frames->fill_color[1] = frames->fill_color[2] = frames->fill_color[3] = 0xFF;

	frames->line_width = (width > height) ? width * 0.003 : height * 0.003;
	if(frames->line_width < 0.1)
	{
		frames->line_width = 0.1;
	}
}

MERGED_COMIC_FRAME* MergedComicFrameNew(COMIC_FRAME** merged, int num_merged)
{
	MERGED_COMIC_FRAME *ret = (MERGED_COMIC_FRAME*)malloc(sizeof(*ret));
	int i;
	(void)memset(ret, 0, sizeof(*ret));
	ret->type = COMIC_FRAME_TYPE_MERGED;
	ret->merged = PointerArrayNew(16);
	ret->points = StructArrayNew(sizeof(COMIC_FRAME_POINT), 16);
	for(i=0; i<num_merged; i++)
	{
		PointerArrayAppend(ret->merged, merged[i]);
	}
	return ret;
}

void DeleteMergedComicFrame(MERGED_COMIC_FRAME** merged_frame)
{
	PointerArrayDestroy(&(*merged_frame)->merged, NULL);
	StructArrayDestroy(&(*merged_frame)->points, NULL);
	free(*merged_frame);
	*merged_frame = NULL;
}

void ReleaseComicFrame(COMIC_FRAMES* frames)
{
	int i;

	for(i=0; i<frames->num_frames; i++)
	{
		if(frames->frames[i].merged != NULL)
		{
			DeleteMergedComicFrame(&frames->frames[i].merged);
		}
	}
	free(frames->frames);
}

void AdoptComicFrameToCanvas(
	COMIC_FRAMES* frames,
	DRAW_WINDOW* canvas,
	LAYER** new_vector,
	LAYER** new_color
)
{
	VECTOR_LINE *line;
	LAYER *top;
	LAYER *vector;
	LAYER *color;
	char layer_name[1024];
	int i, j;

	top = canvas->layer;
	while(top->next != NULL)
	{
		top = top->next;
	}

	i = 1;
	do
	{
		(void)sprintf(layer_name, "%s %d", _("Comic Frame Layer"), i);
	} while(CorrectLayerName(canvas->layer, layer_name) == FALSE);

	vector = CreateLayer(0, 0, canvas->width, canvas->height, 4,
		TYPE_VECTOR_LAYER, top, NULL, layer_name, canvas);

	i = 1;
	do
	{
		(void)sprintf(layer_name, "%s %d", _("Comic Frame Color Layer"), i);
	} while(CorrectLayerName(canvas->layer, layer_name) == FALSE);

	if((frames->flags & COMIC_FRAME_FLAG_FILL_OUT) != 0)
	{
		color = CreateLayer(0, 0, canvas->width, canvas->height, 4,
			TYPE_NORMAL_LAYER, top, vector, layer_name, canvas);
	}
	else
	{
		color = NULL;
	}

	for(i=0; i<frames->num_frames; i++)
	{
		if(frames->frames[i].merged != NULL
			&& (frames->frames[i].merged->flags & COMIC_FRAME_FLAG_NO_LINE) == 0)
		{
			MERGED_COMIC_FRAME *merged = frames->frames[i].merged;
			COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
			size_t buff_size = ((merged->points->num_data + VECTOR_LINE_BUFFER_SIZE - 1) / VECTOR_LINE_BUFFER_SIZE) * VECTOR_LINE_BUFFER_SIZE;
			line = CreateVectorLine((VECTOR_LINE*)vector->layer_data.vector_layer_p->top_data, NULL);
			line->base_data.vector_type = VECTOR_TYPE_STRAIGHT_CLOSE;
			line->num_points = (uint16)merged->points->num_data;
			line->buff_size = (uint32)buff_size;
			line->blur = 0;
			line->outline_hardness = 100;
			line->points = MemoryAllocate(sizeof(*line->points)*buff_size);
			(void)memset(line->points, 0, sizeof(*line->points)*buff_size);
			for(j=0; j<line->num_points; j++)
			{
				line->points[j].pressure = 100;
				line->points[j].size = frames->line_width;
				line->points[j].color[0] = frames->line_color[0];
				line->points[j].color[1] = frames->line_color[1];
				line->points[j].color[2] = frames->line_color[2];
				line->points[j].color[3] = frames->line_color[3];
				line->points[j].x = points[j].point[0];
				line->points[j].y = points[j].point[1];
			}
			vector->layer_data.vector_layer_p->num_lines++;
			vector->layer_data.vector_layer_p->top_data = (VECTOR_DATA*)line;
		}
		else if((frames->frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0
			&& (frames->frames[i].flags & COMIC_FRAME_FLAG_NO_LINE) == 0)
		{
			line = CreateVectorLine((VECTOR_LINE*)vector->layer_data.vector_layer_p->top_data, NULL);
			line->base_data.vector_type = VECTOR_TYPE_STRAIGHT_CLOSE;
			line->num_points = 4;
			line->buff_size = VECTOR_LINE_BUFFER_SIZE;
			line->blur = 0;
			line->outline_hardness = 100;
			line->points = MemoryAllocate(sizeof(*line->points)*VECTOR_LINE_BUFFER_SIZE);
			(void)memset(line->points, 0, sizeof(*line->points)*VECTOR_LINE_BUFFER_SIZE);
			for(j=0; j<4; j++)
			{
				line->points[j].pressure = 100;
				line->points[j].size = frames->line_width;
				line->points[j].color[0] = frames->line_color[0];
				line->points[j].color[1] = frames->line_color[1];
				line->points[j].color[2] = frames->line_color[2];
				line->points[j].color[3] = frames->line_color[3];
				line->points[j].x = frames->frames[i].points[j].point[0];
				line->points[j].y = frames->frames[i].points[j].point[1];
			}
			vector->layer_data.vector_layer_p->num_lines++;
			vector->layer_data.vector_layer_p->top_data = (VECTOR_DATA*)line;
		}
	}
	vector->layer_data.vector_layer_p->flags |= VECTOR_LAYER_RASTERIZE_ALL | VECTOR_LAYER_FIX_LINE;
	RasterizeVectorLayer(canvas, vector, vector->layer_data.vector_layer_p);

	if(color != NULL)
	{
		cairo_set_operator(color->cairo_p, CAIRO_OPERATOR_OVER);
		cairo_set_source_rgba(color->cairo_p, frames->fill_color[0] * DIV_PIXEL,
			frames->fill_color[1] * DIV_PIXEL, frames->fill_color[2] * DIV_PIXEL, frames->fill_color[3] * DIV_PIXEL);
		cairo_rectangle(color->cairo_p, 0, 0, color->width, color->height);
		cairo_fill(color->cairo_p);
		cairo_set_operator(color->cairo_p, CAIRO_OPERATOR_CLEAR);
		for(i=0; i<frames->num_frames; i++)
		{
			if(frames->frames[i].merged != NULL)
			{
				MERGED_COMIC_FRAME *merged = frames->frames[i].merged;
				COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
				cairo_move_to(color->cairo_p, points[0].point[0], points[0].point[1]);
				for(j=1; j<merged->points->num_data; j++)
				{
					cairo_line_to(color->cairo_p, points[j].point[0], points[j].point[1]);
				}
				cairo_close_path(color->cairo_p);
				cairo_fill(color->cairo_p);
			}
			else if((frames->frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
			{
				cairo_move_to(color->cairo_p, frames->frames[i].points[0].point[0], frames->frames[i].points[0].point[1]);
				for(j=1; j<4; j++)
				{
					cairo_line_to(color->cairo_p, frames->frames[i].points[j].point[0], frames->frames[i].points[j].point[1]);
				}
				cairo_close_path(color->cairo_p);
				cairo_fill(color->cairo_p);
			}
		}
		cairo_set_operator(color->cairo_p, CAIRO_OPERATOR_OVER);
	}

	if(color != NULL)
	{
		canvas->num_layer++;
		LayerViewAddLayer(color, canvas->layer, canvas->app->layer_window.view, canvas->num_layer);
	}
	canvas->num_layer++;
	LayerViewAddLayer(vector, canvas->layer, canvas->app->layer_window.view, canvas->num_layer);

	if(new_vector != NULL)
	{
		*new_vector = vector;
	}
	if(new_color != NULL)
	{
		*new_color = color;
	}
}

static gboolean DisplayComicFrameDrawingArea(GtkWidget* widget, GdkEventExpose* event_info, COMIC_FRAME_WIDGET* frame)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_matrix_t matrix;
	int i, j;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	cairo_set_line_width(cairo_p, frame->frames.line_width * frame->back_ground_zoom_rate);

	cairo_set_source_rgba(cairo_p, ((BACK_GROUND_COLOR >> 24) & 0xFF) * DIV_PIXEL,
		((BACK_GROUND_COLOR >> 16) & 0xFF) * DIV_PIXEL, ((BACK_GROUND_COLOR >> 8) & 0xFF) * DIV_PIXEL, (BACK_GROUND_COLOR & 0xFF) * DIV_PIXEL);
	cairo_rectangle(cairo_p, 0, 0, allocate.width, allocate.height);
	cairo_fill(cairo_p);

	cairo_save(cairo_p);
	if((frame->frames.flags & COMIC_FRAME_FLAG_FILL_OUT) != 0)
	{
		cairo_set_source_rgba(cairo_p, frame->frames.fill_color[0] * DIV_PIXEL,
			frame->frames.fill_color[1] * DIV_PIXEL, frame->frames.fill_color[2] * DIV_PIXEL, frame->frames.fill_color[3] * DIV_PIXEL);
		cairo_rectangle(cairo_p, frame->x_margin, frame->y_margin,
			frame->back_ground_width * frame->back_ground_zoom_rate, frame->back_ground_height * frame->back_ground_zoom_rate);
		cairo_fill(cairo_p);

		for(i=0; i<frame->frames.num_frames; i++)
		{
			if(frame->frames.frames[i].merged != NULL)
			{
				MERGED_COMIC_FRAME *merged = frame->frames.frames[i].merged;
				COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
				cairo_move_to(cairo_p, frame->x_margin + points[0].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + points[0].point[1] * frame->back_ground_zoom_rate);
				for(j=1; j<merged->points->num_data; j++)
				{
					cairo_line_to(cairo_p, frame->x_margin + points[j].point[0] * frame->back_ground_zoom_rate,
						frame->y_margin + points[j].point[1] * frame->back_ground_zoom_rate);
				}
				cairo_close_path(cairo_p);
			}
			else if((frame->frames.flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
			{
				cairo_move_to(cairo_p, frame->x_margin + frame->frames.frames[i].points[0].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + frame->frames.frames[i].points[0].point[1] * frame->back_ground_zoom_rate);
				for(j=1; j<4; j++)
				{
					cairo_line_to(cairo_p, frame->x_margin + frame->frames.frames[i].points[j].point[0] * frame->back_ground_zoom_rate,
						frame->y_margin + frame->frames.frames[i].points[j].point[1] * frame->back_ground_zoom_rate);
				}
				cairo_close_path(cairo_p);
			}
		}
		cairo_clip(cairo_p);

	}
	pattern = cairo_pattern_create_for_surface(frame->back_ground_surface);
	cairo_matrix_init_scale(&matrix, 1 / frame->back_ground_zoom_rate, 1 / frame->back_ground_zoom_rate);
	cairo_matrix_translate(&matrix, - frame->x_margin, - frame->y_margin);
	cairo_pattern_set_matrix(pattern, &matrix);
	cairo_set_source(cairo_p, pattern);
	cairo_paint(cairo_p);
	cairo_pattern_destroy(pattern);
	cairo_restore(cairo_p);

	cairo_set_operator(cairo_p, CAIRO_OPERATOR_OVER);
	for(i=0; i<frame->frames.num_frames; i++)
	{
		if(frame->frames.frames[i].merged != NULL)
		{
			MERGED_COMIC_FRAME *merged = frame->frames.frames[i].merged;
			COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
			cairo_move_to(cairo_p, frame->x_margin + points[0].point[0] * frame->back_ground_zoom_rate,
				frame->y_margin + points[0].point[1] * frame->back_ground_zoom_rate);
			for(j=1; j<merged->points->num_data; j++)
			{
				cairo_line_to(cairo_p, frame->x_margin + points[j].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + points[j].point[1] * frame->back_ground_zoom_rate);
			}
			cairo_close_path(cairo_p);

			if(frame->pointed_frame == (COMIC_FRAME*)merged)
			{
				cairo_set_source_rgba(cairo_p, ((SELECTED_COLOR >> 24) & 0xFF) * DIV_PIXEL,
					((SELECTED_COLOR >> 16) & 0xFF) * DIV_PIXEL, ((SELECTED_COLOR >> 8) & 0xFF) * DIV_PIXEL, (SELECTED_COLOR & 0xFF) * DIV_PIXEL);
				cairo_fill_preserve(cairo_p);
			}
		
			cairo_set_source_rgba(cairo_p, frame->frames.line_color[0] * DIV_PIXEL,
				frame->frames.line_color[1] * DIV_PIXEL, frame->frames.line_color[2] * DIV_PIXEL, frame->frames.line_color[3] * DIV_PIXEL);
			cairo_stroke(cairo_p);

			for(j=0; j<merged->points->num_data; j++)
			{
				cairo_arc(cairo_p, frame->x_margin + points[j].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + points[j].point[1] * frame->back_ground_zoom_rate, SELECT_DISTANCE, 0, 2*G_PI);
				if((COMIC_FRAME_POINT*)&points[j] == frame->pointed_point)
				{
					cairo_set_source_rgba(cairo_p, ((SELECTED_COLOR >> 24) & 0xFF) * DIV_PIXEL,
						((SELECTED_COLOR >> 16) & 0xFF) * DIV_PIXEL, ((SELECTED_COLOR >> 8) & 0xFF) * DIV_PIXEL, (SELECTED_COLOR & 0xFF) * DIV_PIXEL);
					cairo_fill_preserve(cairo_p);
					cairo_set_source_rgba(cairo_p, frame->frames.line_color[0] * DIV_PIXEL,
						frame->frames.line_color[1] * DIV_PIXEL, frame->frames.line_color[2] * DIV_PIXEL, frame->frames.line_color[3] * DIV_PIXEL);
				}
				cairo_stroke(cairo_p);
			}
		}
		else if((frame->frames.frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
		{
			cairo_move_to(cairo_p, frame->x_margin + frame->frames.frames[i].points[0].point[0] * frame->back_ground_zoom_rate,
				frame->y_margin + frame->frames.frames[i].points[0].point[1] * frame->back_ground_zoom_rate);
			for(j=1; j<4; j++)
			{
				cairo_line_to(cairo_p, frame->x_margin + frame->frames.frames[i].points[j].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + frame->frames.frames[i].points[j].point[1] * frame->back_ground_zoom_rate);
			}
			cairo_close_path(cairo_p);

			if(frame->pointed_frame == &frame->frames.frames[i])
			{
				cairo_set_source_rgba(cairo_p, ((SELECTED_COLOR >> 24) & 0xFF) * DIV_PIXEL,
					((SELECTED_COLOR >> 16) & 0xFF) * DIV_PIXEL, ((SELECTED_COLOR >> 8) & 0xFF) * DIV_PIXEL, (SELECTED_COLOR & 0xFF) * DIV_PIXEL);
				cairo_fill_preserve(cairo_p);
			}

			if((frame->frames.frames[i].flags & COMIC_FRAME_FLAG_NO_LINE) == 0)
			{
				cairo_set_source_rgba(cairo_p, frame->frames.line_color[0] * DIV_PIXEL,
					frame->frames.line_color[1] * DIV_PIXEL, frame->frames.line_color[2] * DIV_PIXEL, frame->frames.line_color[3] * DIV_PIXEL);
			}
			else
			{
				cairo_set_source_rgba(cairo_p, 0, 0, 0, 0);
			}
			cairo_stroke(cairo_p);

			for(j=0; j<4; j++)
			{
				cairo_arc(cairo_p, frame->x_margin + frame->frames.frames[i].points[j].point[0] * frame->back_ground_zoom_rate,
					frame->y_margin + frame->frames.frames[i].points[j].point[1] * frame->back_ground_zoom_rate, SELECT_DISTANCE, 0, 2*G_PI);
				if(&frame->frames.frames[i].points[j] == frame->pointed_point)
				{
					cairo_set_source_rgba(cairo_p, ((SELECTED_COLOR >> 24) & 0xFF) * DIV_PIXEL,
						((SELECTED_COLOR >> 16) & 0xFF) * DIV_PIXEL, ((SELECTED_COLOR >> 8) & 0xFF) * DIV_PIXEL, (SELECTED_COLOR & 0xFF) * DIV_PIXEL);
					cairo_fill_preserve(cairo_p);
					cairo_set_source_rgba(cairo_p, frame->frames.line_color[0] * DIV_PIXEL,
						frame->frames.line_color[1] * DIV_PIXEL, frame->frames.line_color[2] * DIV_PIXEL, frame->frames.line_color[3] * DIV_PIXEL);
				}
				cairo_stroke(cairo_p);
			}
		}
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static COMIC_FRAME* GetConnectFrame(
	COMIC_FRAMES* frames,
	COMIC_FRAME* frame,
	MERGED_COMIC_FRAME* merged,
	eCOMIC_FRAME_MERGE_TARGET target
)
{
	int x, y;
	int i;

	for(y=0; y<frames->raws; y++)
	{
		for(x=0; x<frames->columns; x++)
		{
			if(&frames->frames[y*frames->columns+x] == frame)
			{
				switch(target)
				{
				case COMIC_FRAME_MERGE_TARGET_LEFT:
					if(x > 0)
					{
						for(i=0; i<(int)merged->merged->num_data; i++)
						{
							if(&frames->frames[y*frames->columns+(x-1)]
								== (COMIC_FRAME*)merged->merged->buffer[i])
							{
								return &frames->frames[y*frames->columns+(x-1)];
							}
						}
					}
					return NULL;
				case COMIC_FRAME_MERGE_TARGET_RIGHT:
					if(x < frames->columns - 1)
					{
						for(i=0; i<(int)merged->merged->num_data; i++)
						{
							if(&frames->frames[y*frames->columns+(x+1)]
								== (COMIC_FRAME*)merged->merged->buffer[i])
							{
								return &frames->frames[y*frames->columns+(x+1)];
							}
						}
					}
					return NULL;
				case COMIC_FRAME_MERGE_TARGET_UPPER:
					if(y > 0)
					{
						for(i=0; i<(int)merged->merged->num_data; i++)
						{
							if(&frames->frames[(y-1)*frames->columns+x]
								== (COMIC_FRAME*)merged->merged->buffer[i])
							{
								return &frames->frames[(y-1)*frames->columns+x];
							}
						}
					}
					return NULL;
				case COMIC_FRAME_MERGE_TARGET_UNDER:
					if(y < frames->raws - 1)
					{
						for(i=0; i<(int)merged->merged->num_data; i++)
						{
							if(&frames->frames[(y+1)*frames->columns+x]
								== (COMIC_FRAME*)merged->merged->buffer[i])
							{
								return &frames->frames[(y+1)*frames->columns+x];
							}
						}
					}
					return NULL;
				}
				return NULL;
			}
		}
	}

	return NULL;
}

static gboolean MergedFrameAppendPoint(MERGED_COMIC_FRAME* merged, COMIC_FRAME_POINT* point, POINTER_ARRAY* points)
{
	int i;

	for(i=0; i<(int)points->num_data; i++)
	{
		if(point == (COMIC_FRAME_POINT*)points->buffer[i])
		{
			return FALSE;
		}
	}

	StructArrayAppend(merged->points, point);
	PointerArrayAppend(points, point);

	return TRUE;
}

static void MergedFrameTraceLine(
	COMIC_FRAMES* frames,
	COMIC_FRAME* frame,
	MERGED_COMIC_FRAME* merged,
	eCOMIC_FRAME_MERGE_TARGET target,
	POINTER_ARRAY* points,
	eCOMIC_FRAME_POINT_INDEX index
)
{
	COMIC_FRAME *connect = GetConnectFrame(frames, frame, merged, target);

	switch(target)
	{
	case COMIC_FRAME_MERGE_TARGET_LEFT:
		if(index == COMIC_FRAME_POINT_INDEX_LEFT_UPPER)
		{
			if(connect == NULL)
			{
				if(MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER], points) == FALSE)
				{
					return;
				}
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
			}
			else
			{
				COMIC_FRAME *upper = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UPPER);
				if(upper == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER], points);
					MergedFrameTraceLine(frames, upper, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
				}
			}
		}
		else
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
			}
			else
			{
				COMIC_FRAME *under = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UNDER);
				if(under == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER], points);
					MergedFrameTraceLine(frames, under, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
				}
			}
		}
		break;
	case COMIC_FRAME_MERGE_TARGET_RIGHT:
		if(index == COMIC_FRAME_POINT_INDEX_RIGHT_UPPER)
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
			}
			else
			{
				COMIC_FRAME *upper = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UPPER);
				if(upper == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER], points);
					MergedFrameTraceLine(frames, upper, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
				}
			}
		}
		else
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
			}
			else
			{
				COMIC_FRAME *under = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UNDER);
				if(under == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER], points);
					MergedFrameTraceLine(frames, under, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
				}
			}
		}
		break;
	case COMIC_FRAME_MERGE_TARGET_UPPER:
		if(index == COMIC_FRAME_POINT_INDEX_LEFT_UPPER)
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
			}
			else
			{
				COMIC_FRAME *left = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_LEFT);
				if(left == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER], points);
					MergedFrameTraceLine(frames, left, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
				}
			}
		}
		else
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
			}
			else
			{
				COMIC_FRAME *right = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_RIGHT);
				if(right == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UPPER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER], points);
					MergedFrameTraceLine(frames, right, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
				}
			}
		}
		break;
	case COMIC_FRAME_MERGE_TARGET_UNDER:
		if(index == COMIC_FRAME_POINT_INDEX_LEFT_UNDER)
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_LEFT_UNDER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
			}
			else
			{
				COMIC_FRAME *left = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_LEFT);
				if(left == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER], points);
					MergedFrameTraceLine(frames, left, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UPPER);
				}
			}
		}
		else
		{
			if(connect == NULL)
			{
				(void)MergedFrameAppendPoint(merged, &frame->points[COMIC_FRAME_POINT_INDEX_RIGHT_UNDER], points);
				MergedFrameTraceLine(frames, frame, merged, COMIC_FRAME_MERGE_TARGET_LEFT, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);
			}
			else
			{
				COMIC_FRAME *right = GetConnectFrame(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_RIGHT);
				if(right == NULL)
				{
					MergedFrameTraceLine(frames, connect, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_RIGHT_UNDER);
				}
				else
				{
					(void)MergedFrameAppendPoint(merged, &connect->points[COMIC_FRAME_POINT_INDEX_RIGHT_UPPER], points);
					MergedFrameTraceLine(frames, right, merged, COMIC_FRAME_MERGE_TARGET_RIGHT, points, COMIC_FRAME_POINT_INDEX_RIGHT_UPPER);
				}
			}
		}
		break;
	}
}

static void MergeFrameSetPoints(COMIC_FRAMES* frames, MERGED_COMIC_FRAME* merged)
{
	POINTER_ARRAY *points = PointerArrayNew(frames->raws*frames->columns*4);
	COMIC_FRAME *target = (COMIC_FRAME*)merged->merged->buffer[0];

	merged->points->num_data = 0;
	MergedFrameAppendPoint(merged, &target->points[COMIC_FRAME_POINT_INDEX_LEFT_UPPER], points);
	MergedFrameTraceLine(frames, target, merged, COMIC_FRAME_MERGE_TARGET_UNDER, points, COMIC_FRAME_POINT_INDEX_LEFT_UNDER);

	PointerArrayDestroy(&points, NULL);
}

static void ReorderMergedFrames(MERGED_COMIC_FRAME* merged)
{
	void *swap;
	int loop;
	int i;

	for(loop=(int)merged->merged->num_data-1; loop>0; loop--)
	{
		for(i=0; i<loop; i++)
		{
			if(merged->merged->buffer[i] > merged->merged->buffer[i+1])
			{
				swap = merged->merged->buffer[i];
				merged->merged->buffer[i] = merged->merged->buffer[i+1];
				merged->merged->buffer[i+1] = swap;
			}
		}
	}
}

static MERGED_COMIC_FRAME* GetMergedFrame(COMIC_FRAMES* frames, COMIC_FRAME* frame)
{
	int i, j;

	for(i=0; i<frames->raws*frames->columns; i++)
	{
		if(frames->frames[i].merged != NULL)
		{
			for(j=0; j<(int)frames->frames[i].merged->merged->num_data; j++)
			{
				if((COMIC_FRAME*)frames->frames[i].merged->merged->buffer[j] == frame)
				{
					return frames->frames[i].merged;
				}
			}
		}
	}

	return NULL;
}

static void MergeMenuSelected(GtkWidget* menu, COMIC_FRAME_WIDGET* frame)
{
	MERGED_COMIC_FRAME *update;
	COMIC_FRAME_POINT points[4];
	eCOMIC_FRAME_MERGE_TARGET target =
		(eCOMIC_FRAME_MERGE_TARGET)g_object_get_data(G_OBJECT(menu), "merge_target");
	COMIC_FRAME *frames[2];
	COMIC_FRAME *left = frame->pointed_frame->left;
	COMIC_FRAME *right = frame->pointed_frame->right;
	COMIC_FRAME *upper = frame->pointed_frame->upper;
	COMIC_FRAME *under = frame->pointed_frame->under;
	frames[0] = frame->pointed_frame;
	switch(target)
	{
	case COMIC_FRAME_MERGE_TARGET_LEFT:
		frames[1] = frame->pointed_frame->left;
		left = frames[1]->left;
		points[0] = frames[1]->points[0];
		points[1] = frames[1]->points[1];
		points[2] = frames[0]->points[2];
		points[3] = frames[0]->points[3];
		break;
	case COMIC_FRAME_MERGE_TARGET_RIGHT:
		frames[1] = frame->pointed_frame->right;
		right = frames[1]->right;
		points[0] = frames[0]->points[0];
		points[1] = frames[0]->points[1];
		points[2] = frames[1]->points[2];
		points[3] = frames[1]->points[3];
		break;
	case COMIC_FRAME_MERGE_TARGET_UPPER:
		frames[1] = frame->pointed_frame->upper;
		upper = frames[1]->upper;
		points[0] = frames[1]->points[0];
		points[1] = frames[0]->points[1];
		points[2] = frames[0]->points[2];
		points[3] = frames[1]->points[3];
		break;
	case COMIC_FRAME_MERGE_TARGET_UNDER:
		frames[1] = frame->pointed_frame->under;
		under = frames[1]->under;
		points[0] = frames[0]->points[0];
		points[1] = frames[1]->points[1];
		points[2] = frames[1]->points[2];
		points[3] = frames[0]->points[3];
		break;
	}

	if(frames[0]->type == COMIC_FRAME_TYPE_SINGLE
		&& (frames[0]->flags & COMIC_FRAME_FLAG_INVISIBLE) == 0
		&& frames[1]->type == COMIC_FRAME_TYPE_SINGLE
		&& (frames[1]->flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
	{
		frame->pointed_frame->merged = MergedComicFrameNew(frames, 2);
		frames[0]->flags |= COMIC_FRAME_FLAG_INVISIBLE;
		frames[1]->flags |= COMIC_FRAME_FLAG_INVISIBLE;
		update = frame->pointed_frame->merged;
		
		StructArrayAppend(update->points, &points[0]);
		StructArrayAppend(update->points, &points[1]);
		StructArrayAppend(update->points, &points[2]);
		StructArrayAppend(update->points, &points[3]);
	}
	else
	{
		MERGED_COMIC_FRAME *merged;
		if(frames[0]->type == COMIC_FRAME_TYPE_SINGLE)
		{
			if((merged = GetMergedFrame(&frame->frames, frames[0])) == NULL)
			{
				if((merged = GetMergedFrame(&frame->frames, frames[1])) == NULL)
				{
					return;
				}
				PointerArrayAppend(merged->merged, frames[0]);
				frames[0]->flags |= COMIC_FRAME_FLAG_INVISIBLE;
			}
			else
			{
				PointerArrayAppend(merged->merged, frames[1]);
				frames[1]->flags |= COMIC_FRAME_FLAG_INVISIBLE;
			}
		}
		else
		{
			merged = (MERGED_COMIC_FRAME*)frames[0];
			PointerArrayAppend(merged->merged, frames[1]);
			frames[1]->flags |= COMIC_FRAME_FLAG_INVISIBLE;
		}
		ReorderMergedFrames(merged);
		MergeFrameSetPoints(&frame->frames, merged);
		update = merged;
	}

	update->left = left;
	update->right = right;
	update->upper = upper;
	update->under = under;

	gtk_widget_queue_draw(frame->drawing_area);
}

static void NoLineMenuToggled(GtkWidget* menu_item, COMIC_FRAME* frame)
{
	if(gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(menu_item)) == FALSE)
	{
		if(frame->type == COMIC_FRAME_TYPE_SINGLE)
		{
			frame->flags &= ~(COMIC_FRAME_FLAG_NO_LINE);
		}
		else
		{
			((MERGED_COMIC_FRAME*)frame)->flags &= ~(COMIC_FRAME_FLAG_NO_LINE);
		}
	}
	else
	{
		if(frame->type == COMIC_FRAME_TYPE_SINGLE)
		{
			frame->flags |= COMIC_FRAME_FLAG_NO_LINE;
		}
		else
		{
			((MERGED_COMIC_FRAME*)frame)->flags |= COMIC_FRAME_FLAG_NO_LINE;
		}
	}
}

static gboolean ComicFrameButtonPress(GtkWidget* widget, GdkEventButton* event_info, COMIC_FRAME_WIDGET* frame)
{
	if(event_info->button == 1)
	{
		FLOAT_T compare[2];
		int i, j;

		frame->selected_frame = NULL;
		frame->selected_point = NULL;

		for(i=0; i<frame->frames.num_frames && frame->selected_frame == NULL; i++)
		{
			if(frame->frames.frames[i].merged != NULL)
			{
				MERGED_COMIC_FRAME *merged = frame->frames.frames[i].merged;
				COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
				for(j=0; j<merged->points->num_data && frame->selected_point == NULL; j++)
				{
					compare[0] = points[j].point[0] * frame->back_ground_zoom_rate + frame->x_margin;
					compare[1] = points[j].point[1] * frame->back_ground_zoom_rate + frame->y_margin;
					if((event_info->x - compare[0]) * (event_info->x - compare[0]) + (event_info->y - compare[1]) * (event_info->y - compare[1])
						<= SELECT_DISTANCE)
					{
						frame->selected_frame = (COMIC_FRAME*)merged;
						frame->selected_point = (COMIC_FRAME_POINT*)&points[j];
						break;
					}
				}
			}
			else if((frame->frames.frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
			{
				for(j=0; j<4 && frame->selected_point == NULL; j++)
				{
					compare[0] = frame->frames.frames[i].points[j].point[0] * frame->back_ground_zoom_rate + frame->x_margin;
					compare[1] = frame->frames.frames[i].points[j].point[1] * frame->back_ground_zoom_rate + frame->y_margin;
					if((event_info->x - compare[0]) * (event_info->x - compare[0]) + (event_info->y - compare[1]) * (event_info->y - compare[1])
						<= SELECT_DISTANCE)
					{
						frame->selected_frame = &frame->frames.frames[i];
						frame->selected_point = &frame->frames.frames[i].points[j];
						break;
					}
				}
			}
		}

		if(frame->selected_frame == NULL)
		{
			compare[0] = event_info->x * frame->back_ground_zoom_rate + frame->x_margin;
			compare[1] = event_info->y * frame->back_ground_zoom_rate + frame->y_margin;
			for(i=0; i<frame->frames.num_frames && frame->selected_frame == NULL; i++)
			{
				if(frame->frames.frames[i].merged != NULL)
				{
					MERGED_COMIC_FRAME *merged = frame->frames.frames[i].merged;
					COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;
					for(j=0; j<merged->points->num_data-2; j++)
					{
						if(IsPointInTriangle(compare, points[j].point,
							points[j+1].point, points[j+2].point) != FALSE)
						{
							frame->selected_frame = (COMIC_FRAME*)merged;
							break;
						}
					}
					if(frame->selected_frame == NULL)
					{
						if(IsPointInTriangle(compare, points[j].point,
							points[0].point, points[1].point) != FALSE)
						{
							frame->selected_frame = (COMIC_FRAME*)merged;
							break;
						}
					}
					else
					{
						break;
					}
				}
				else if((frame->frames.frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
				{
					if(IsPointInTriangle(compare, frame->frames.frames[i].points[0].point,
						frame->frames.frames[i].points[1].point, frame->frames.frames[i].points[2].point) != FALSE)
					{
						frame->selected_frame = &frame->frames.frames[i];
						break;
					}
					else if(IsPointInTriangle(compare, frame->frames.frames[i].points[1].point,
						frame->frames.frames[i].points[2].point, frame->frames.frames[i].points[3].point) != FALSE)
					{
						frame->selected_frame = &frame->frames.frames[i];
						break;
					}
				}
			}
		}
	}
	else if(event_info->button == 3)
	{
		if(frame->pointed_frame != NULL)
		{
			GtkWidget *menu = gtk_menu_new();
			GtkWidget *menu_item;

			if(frame->pointed_frame->left != NULL)
			{
				menu_item = gtk_menu_item_new_with_label(
					_("Merge Left"));
				gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);
				g_object_set_data(G_OBJECT(menu_item), "merge_target", GINT_TO_POINTER(COMIC_FRAME_MERGE_TARGET_LEFT));
				(void)g_signal_connect(G_OBJECT(menu_item), "activate",
					G_CALLBACK(MergeMenuSelected), frame);
			}
			if(frame->pointed_frame->right != NULL)
			{
				menu_item = gtk_menu_item_new_with_label(
					_("Merge Right"));
				gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);
				g_object_set_data(G_OBJECT(menu_item), "merge_target", GINT_TO_POINTER(COMIC_FRAME_MERGE_TARGET_RIGHT));
				(void)g_signal_connect(G_OBJECT(menu_item), "activate",
					G_CALLBACK(MergeMenuSelected), frame);
			}
			if(frame->pointed_frame->upper != NULL)
			{
				menu_item = gtk_menu_item_new_with_label(
					_("Merge Upper"));
				gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);
				g_object_set_data(G_OBJECT(menu_item), "merge_target", GINT_TO_POINTER(COMIC_FRAME_MERGE_TARGET_UPPER));
				(void)g_signal_connect(G_OBJECT(menu_item), "activate",
					G_CALLBACK(MergeMenuSelected), frame);
			}
			if(frame->pointed_frame->under != NULL)
			{
				menu_item = gtk_menu_item_new_with_label(
					_("Merge Under"));
				gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);
				g_object_set_data(G_OBJECT(menu_item), "merge_target", GINT_TO_POINTER(COMIC_FRAME_MERGE_TARGET_UNDER));
				(void)g_signal_connect(G_OBJECT(menu_item), "activate",
					G_CALLBACK(MergeMenuSelected), frame);
			}

			menu_item = gtk_check_menu_item_new_with_label(
				_("No Liine"));
			gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);
			if(frame->pointed_frame->type == COMIC_FRAME_TYPE_SINGLE)
			{
				gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(menu_item),
					frame->pointed_frame->flags & COMIC_FRAME_FLAG_NO_LINE);
			}
			else
			{
				gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(menu_item),
					((MERGED_COMIC_FRAME*)frame->pointed_frame)->flags & COMIC_FRAME_FLAG_NO_LINE);
			}
			(void)g_signal_connect(G_OBJECT(menu_item), "toggled",
				G_CALLBACK(NoLineMenuToggled), frame->pointed_frame);

			gtk_menu_popup(GTK_MENU(menu), NULL, NULL, NULL,
				NULL, event_info->button, event_info->time);

			gtk_widget_show_all(menu);
		}
	}

	gtk_widget_queue_draw(widget);

	return TRUE;
}

static void MoveComicFramePointX(COMIC_FRAME_POINT* point, FLOAT_T diff_x)
{
	int i;

	if((point->flags & COMIC_FRAME_FLAG_X_MOVED) == 0)
	{
		point->flags |= COMIC_FRAME_FLAG_X_MOVED;
		point->point[0] += diff_x;
		for(i=0; i<4; i++)
		{
			if(point->x_link[i] != NULL)
			{
				MoveComicFramePointX(point->x_link[i], diff_x);
			}
		}
	}
}

static void MoveComicFramePointY(COMIC_FRAME_POINT* point, FLOAT_T diff_y)
{
	int i;

	if((point->flags & COMIC_FRAME_FLAG_Y_MOVED) == 0)
	{
		point->flags |= COMIC_FRAME_FLAG_Y_MOVED;
		point->point[1] += diff_y;
		for(i=0; i<4; i++)
		{
			if(point->y_link[i] != NULL)
			{
				MoveComicFramePointY(point->y_link[i], diff_y);
			}
		}
	}
}

static gboolean ComicFrameMotion(GtkWidget* widget, GdkEventMotion* event_info, COMIC_FRAME_WIDGET* frame)
{
	gdouble x, y;
	GdkModifierType state;
	FLOAT_T compare[2];
	int i, j;

	if(event_info->is_hint != FALSE)
	{
		gint int_x, int_y;
#if GTK_MAJOR_VERSION <= 2
		gdk_window_get_pointer(event_info->window, &int_x, &int_y, &state);
#else
		gdk_window_get_device_position(event_info->window, event_info->device,
			&int_x, &int_y, &state);
#endif
		x = int_x,	y = int_y;
	}
	else
	{
		state = event_info->state;
		x = event_info->x,	y = event_info->y;
	}

	if(frame->selected_frame == NULL)
	{
		frame->pointed_frame = NULL;
		frame->pointed_point = NULL;

		for(i=0; i<frame->frames.num_frames && frame->selected_frame == NULL; i++)
		{
			if(frame->frames.frames[i].merged != NULL)
			{
				MERGED_COMIC_FRAME *merged = frame->frames.frames[i].merged;
				COMIC_FRAME_POINT *points = (COMIC_FRAME_POINT*)merged->points->buffer;

				for(j=0; j<merged->points->num_data && frame->selected_point == NULL; j++)
				{
					compare[0] = points[j].point[0] * frame->back_ground_zoom_rate + frame->x_margin;
					compare[1] = points[j].point[1] * frame->back_ground_zoom_rate + frame->y_margin;
					if((event_info->x - compare[0]) * (event_info->x - compare[0]) + (event_info->y - compare[1]) * (event_info->y - compare[1])
						<= SELECT_DISTANCE)
					{
						frame->pointed_frame = (COMIC_FRAME*)merged;
						frame->pointed_point = (COMIC_FRAME_POINT*)&points[j];
						break;
					}
				}

				compare[0] = (x - frame->x_margin) / frame->back_ground_zoom_rate;
				compare[1] = (y - frame->y_margin) / frame->back_ground_zoom_rate;
				for(j=0; j<merged->points->num_data-2 && frame->pointed_frame == NULL; j++)
				{
					if(IsPointInTriangle(compare, points[j].point,
						points[j+1].point, points[j+2].point) != FALSE)
					{
						frame->pointed_frame = (COMIC_FRAME*)merged;
						break;
					}
				}
				if(frame->pointed_frame == NULL)
				{
					if(IsPointInTriangle(compare, points[j].point,
						points[j+1].point, points[0].point) != FALSE)
					{
						frame->pointed_frame = (COMIC_FRAME*)merged;
						break;
					}
					if(IsPointInTriangle(compare, points[j+1].point,
						points[0].point, points[1].point) != FALSE)
					{
						frame->pointed_frame = (COMIC_FRAME*)merged;
						break;
					}
				}
				else
				{
					break;
				}
			}
			else if((frame->frames.frames[i].flags & COMIC_FRAME_FLAG_INVISIBLE) == 0)
			{
				for(j=0; j<4 && frame->selected_point == NULL; j++)
				{
					compare[0] = frame->frames.frames[i].points[j].point[0] * frame->back_ground_zoom_rate + frame->x_margin;
					compare[1] = frame->frames.frames[i].points[j].point[1] * frame->back_ground_zoom_rate + frame->y_margin;
					if((x - compare[0]) * (x - compare[0]) + (y - compare[1]) * (y - compare[1])
						<= SELECT_DISTANCE)
					{
						frame->pointed_frame = &frame->frames.frames[i];
						frame->pointed_point = &frame->frames.frames[i].points[j];
						break;
					}
				}
			}

			if(frame->pointed_frame == NULL)
			{
				compare[0] = (x - frame->x_margin) / frame->back_ground_zoom_rate;
				compare[1] = (y - frame->y_margin) / frame->back_ground_zoom_rate;
				for(i=0; i<frame->frames.num_frames && frame->selected_frame == NULL; i++)
				{
					if(IsPointInTriangle(compare, frame->frames.frames[i].points[0].point,
						frame->frames.frames[i].points[1].point, frame->frames.frames[i].points[2].point) != FALSE)
					{
						frame->pointed_frame = &frame->frames.frames[i];
						break;
					}
					else if(IsPointInTriangle(compare, frame->frames.frames[i].points[1].point,
						frame->frames.frames[i].points[2].point, frame->frames.frames[i].points[3].point) != FALSE)
					{
						frame->pointed_frame = &frame->frames.frames[i];
						break;
					}
				}
			}
		}
	}	// if(frame->selected_frame == NULL)
	else
	{
		FLOAT_T diff_x,	diff_y;

		if(frame->selected_point != NULL)
		{
			compare[0] = (x - frame->x_margin) / frame->back_ground_zoom_rate;
			compare[1] = (y - frame->y_margin) / frame->back_ground_zoom_rate;
			diff_x = compare[0] - frame->selected_point->point[0];
			diff_y = compare[1] - frame->selected_point->point[1];
			MoveComicFramePointX(frame->selected_point, diff_x);
			MoveComicFramePointY(frame->selected_point, diff_y);
			for(i=0; i<frame->frames.num_frames; i++)
			{
				for(j=0; j<4; j++)
				{
					frame->frames.frames[i].points[j].flags &= ~(COMIC_FRAME_FLAG_X_MOVED | COMIC_FRAME_FLAG_Y_MOVED);
				}
			}
		}	// if(frame->selected_point != NULL)
	}	// if(frame->selected_frame == NULL) else

	gtk_widget_queue_draw(widget);

	return TRUE;
}

static gboolean ComicFrameButtonRelease(GtkWidget* widget, GdkEventButton* event_info, COMIC_FRAME_WIDGET* frame)
{
	if(event_info->button == 1)
	{
		frame->selected_frame = NULL;
		frame->selected_point = NULL;
	}

	return TRUE;
}

static void AddComicFrameHistory(
	DRAW_WINDOW* canvas,
	COMIC_FRAMES* frame,
	LAYER* new_vector,
	LAYER* new_color,
	const char* plug_in_name
)
{
	MEMORY_STREAM *stream = CreateMemoryStream(canvas->stride * canvas->height * 2);
	MEMORY_STREAM *vector_stream = CreateMemoryStream(4096);
	MEMORY_STREAM *write_stream = CreateMemoryStream(4096);
	size_t data_size_point;
	size_t before_point;
	guint32 data_size;

	data_size = (guint32)strlen(new_vector->name) + 1;
	(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
	(void)MemWrite(new_vector->name, 1, data_size, stream);

	if(new_color != NULL)
	{
		data_size = (guint32)strlen(new_color->name) + 1;
		(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
		(void)MemWrite(new_color->name, 1, data_size, stream);
	}
	else
	{
		data_size = 0;
		(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
	}

	WriteVectorLineData(new_vector, (void*)stream,
		(stream_func_t)MemWrite, vector_stream, write_stream, Z_DEFAULT_COMPRESSION);

	if(new_color != NULL)
	{
		data_size_point = MemTell(stream);
		(void)MemSeek(stream, sizeof(data_size), SEEK_CUR);
		WritePNGStream(stream, (stream_func_t)MemWrite, NULL, new_color->pixels,
			new_color->width, new_color->height, new_color->stride, new_color->channel, 0, Z_DEFAULT_COMPRESSION);
		before_point = MemTell(stream);
		(void)MemSeek(stream, (long)data_size_point, SEEK_SET);
		data_size = (guint32)(before_point - data_size_point - sizeof(data_size));
		MemWrite(&data_size, sizeof(data_size), 1, stream);
		(void)MemSeek(stream, (long)before_point, SEEK_SET);
	}

	AddPlugInHistory(canvas, plug_in_name, stream->buff_ptr, stream->data_point);

	(void)DeleteMemoryStream(stream);
	(void)DeleteMemoryStream(vector_stream);
	(void)DeleteMemoryStream(write_stream);
}

static void ComicFrameDrawingAreaChangeSize(GtkWidget* drawing_area, GtkAllocation* allocation, COMIC_FRAME_WIDGET* frame)
{
	if((FLOAT_T)allocation->width / frame->back_ground_width
		> (FLOAT_T)allocation->height / frame->back_ground_height)
	{
		frame->back_ground_zoom_rate = (FLOAT_T)allocation->height / frame->back_ground_height;
		frame->x_margin = (int)((allocation->width - frame->back_ground_width * frame->back_ground_zoom_rate) * 0.5);
		frame->y_margin = 0;
	}
	else
	{
		frame->back_ground_zoom_rate = (FLOAT_T)allocation->width / frame->back_ground_width;
		frame->x_margin = 0;
		frame->y_margin = (int)((allocation->height - frame->back_ground_height * frame->back_ground_zoom_rate) * 0.5);
	}
}

static void ComicFrameChangeLineWidth(GtkWidget* spin_button, COMIC_FRAME_WIDGET* frame)
{
	frame->frames.line_width = gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin_button));

	gtk_widget_queue_draw(frame->drawing_area);
}

static void ComicFrameChangeLineColor(GtkWidget* color_button, COMIC_FRAME_WIDGET* frame)
{
	GdkColor color;
	uint16 alpha;
	gtk_color_button_get_color(GTK_COLOR_BUTTON(color_button), &color);
	alpha = gtk_color_button_get_alpha(GTK_COLOR_BUTTON(color_button));

	frame->frames.line_color[0] = color.red >> 8;
	frame->frames.line_color[1] = color.green >> 8;
	frame->frames.line_color[2] = color.blue >> 8;
	frame->frames.line_color[3] = (uint8)(alpha >> 8);

	gtk_widget_queue_draw(frame->drawing_area);
}

static void ComicFrameSetFillOut(GtkWidget* check_button, COMIC_FRAME_WIDGET* frame)
{
	if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check_button)) == FALSE)
	{
		frame->frames.flags &= ~(COMIC_FRAME_FLAG_FILL_OUT);
	}
	else
	{
		frame->frames.flags |= COMIC_FRAME_FLAG_FILL_OUT;
	}

	gtk_widget_queue_draw(frame->drawing_area);
}

static void ComicFrameChangeFillColor(GtkWidget* color_button, COMIC_FRAME_WIDGET* frame)
{
	GdkColor color;
	uint16 alpha;
	gtk_color_button_get_color(GTK_COLOR_BUTTON(color_button), &color);
	alpha = gtk_color_button_get_alpha(GTK_COLOR_BUTTON(color_button));

	frame->frames.fill_color[0] = color.red >> 8;
	frame->frames.fill_color[1] = color.green >> 8;
	frame->frames.fill_color[2] = color.blue >> 8;
	frame->frames.fill_color[3] = (uint8)(alpha >> 8);

	gtk_widget_queue_draw(frame->drawing_area);
}

void InitializeComicFrameWidget(
	COMIC_FRAME_WIDGET* frame,
	GtkWidget* box,
	APPLICATION* app
)
{
	GtkWidget *vbox;
	GtkWidget *hbox;
	GdkColor color;
	GtkWidget *label;
	GtkWidget *control;
	GtkWidget *layout;
	char str[1024];

	frame->drawing_area = gtk_drawing_area_new();

	gtk_widget_set_events(frame->drawing_area,
		GDK_EXPOSURE_MASK | GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK
			| GDK_POINTER_MOTION_HINT_MASK | GDK_BUTTON_RELEASE_MASK
	);
	gtk_widget_set_size_request(frame->drawing_area, 300, 300);

#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "expose_event", G_CALLBACK(DisplayComicFrameDrawingArea), frame);
#else
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "draw", G_CALLBACK(DisplayComicFrameDrawingArea), frame);
#endif
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "button_press_event",
		G_CALLBACK(ComicFrameButtonPress), frame);
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "motion_notify_event",
		G_CALLBACK(ComicFrameMotion), frame);
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "button_release_event",
		G_CALLBACK(ComicFrameButtonRelease), frame);
	(void)g_signal_connect(G_OBJECT(frame->drawing_area), "size_allocate",
		G_CALLBACK(ComicFrameDrawingAreaChangeSize), frame);

	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), frame->drawing_area, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, TRUE, TRUE, 0);

	gtk_box_pack_start(GTK_BOX(hbox), gtk_hseparator_new(), FALSE, FALSE, 0);

	vbox = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), vbox, FALSE, FALSE, 0);

	layout = gtk_table_new(4, 2, FALSE);
	gtk_box_pack_start(GTK_BOX(hbox), layout, FALSE, FALSE, 0);

	(void)sprintf(str, "%s : ", GetLabelString(app, "Line Width"));
	label = gtk_label_new(str);
	control = gtk_spin_button_new_with_range(0.1, 500, 0.1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(control), frame->frames.line_width);
	(void)g_signal_connect(G_OBJECT(control), "value_changed", G_CALLBACK(ComicFrameChangeLineWidth), frame);
	gtk_table_attach_defaults(GTK_TABLE(layout), label, 0, 1, 0, 1);
	gtk_table_attach_defaults(GTK_TABLE(layout), control, 1, 2, 0, 1);

	(void)sprintf(str, "%s : ", GetLabelString(app, "Line Color"));
	label = gtk_label_new(str);
	color.red = frame->frames.line_color[0] | (frame->frames.line_color[0] << 8);
	color.green = frame->frames.line_color[1] | (frame->frames.line_color[1] << 8);
	color.blue = frame->frames.line_color[2] | (frame->frames.line_color[2] << 8);
	control = gtk_color_button_new_with_color(&color);
	gtk_color_button_set_use_alpha(GTK_COLOR_BUTTON(control), TRUE);
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON(control), frame->frames.line_color[3] | (frame->frames.line_color[3] << 8));
	gtk_table_attach_defaults(GTK_TABLE(layout), label, 0, 1, 1, 2);
	gtk_table_attach_defaults(GTK_TABLE(layout), control, 1, 2, 1, 2);
	(void)g_signal_connect(G_OBJECT(control), "color-set",
		G_CALLBACK(ComicFrameChangeLineColor), frame);

	control = gtk_check_button_new_with_label(_("Fill Out of Frames"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), frame->frames.flags & COMIC_FRAME_FLAG_FILL_OUT);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(ComicFrameSetFillOut), frame);
	gtk_table_attach_defaults(GTK_TABLE(layout), control, 0, 2, 2, 3);

	(void)sprintf(str, "%s : ", GetLabelString(app, "Fill Color"));
	label = gtk_label_new(str);
	color.red = frame->frames.fill_color[0] | (frame->frames.fill_color[0] << 8);
	color.green = frame->frames.fill_color[1] | (frame->frames.fill_color[1] << 8);
	color.blue = frame->frames.fill_color[2] | (frame->frames.fill_color[2] << 8);
	control = gtk_color_button_new_with_color(&color);
	gtk_color_button_set_use_alpha(GTK_COLOR_BUTTON(control), TRUE);
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON(control), frame->frames.fill_color[3] | (frame->frames.line_color[3] << 8));
	gtk_table_attach_defaults(GTK_TABLE(layout), label, 0, 1, 3, 4);
	gtk_table_attach_defaults(GTK_TABLE(layout), control, 1, 2, 3, 4);
	(void)g_signal_connect(G_OBJECT(control), "color-set",
		G_CALLBACK(ComicFrameChangeFillColor), frame);
}

G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{
	COMIC_FRAME_WIDGET frame = {0};
	DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
	LAYER *back;
	GtkWidget *dialog;
	GtkWidget *width_input;
	GtkWidget *height_input;
	GtkWidget *x_margin_input;
	GtkWidget *y_margin_input;
	GtkWidget *cell_x_distance;
	GtkWidget *cell_y_distance;
	GtkWidget *vbox;
	GtkWidget *hbox;
	GtkWidget *label;
	char str[1024];
	gint result;

	if(canvas == NULL)
	{
		return 0;
	}

	setlocale(LC_ALL, "");
	bindtextdomain("comic_frame", "./lang");
	(void)sprintf(str, "comic_frame_%s", setlocale(LC_COLLATE, NULL));
	textdomain("comic_frame_JP");

	back = MixLayerForSaveWithBackGround(canvas);
	frame.back_ground_width = canvas->width;
	frame.back_ground_height = canvas->height;
	frame.back_ground_image = back->pixels;
	frame.back_ground_surface = back->surface_p;

	dialog = gtk_dialog_new_with_buttons("Comic Frame",
		GTK_WINDOW(app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_STOCK_OK, GTK_RESPONSE_OK,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		NULL
	);

	vbox = gtk_vbox_new(FALSE, 0);
	(void)sprintf(str, "%s : ", _("Raws"));
	label = gtk_label_new(str);
	width_input = gtk_spin_button_new_with_range(1, 20, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(width_input), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(width_input), DEFAULT_COMIC_FRAME_RAWS);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), width_input, TRUE, TRUE, 0);
	(void)sprintf(str, "%s : ", _("Columns"));
	label = gtk_label_new(str);
	height_input = gtk_spin_button_new_with_range(1, 20, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(height_input), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(height_input), DEFAULT_COMIC_FRAME_COLUMNS);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), height_input, TRUE, TRUE, 0);
	(void)sprintf(str, "%s : ", _("X Margin"));
	label = gtk_label_new(str);
	x_margin_input = gtk_spin_button_new_with_range(0, canvas->width, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(x_margin_input), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(x_margin_input), canvas->width * 0.05);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), x_margin_input, TRUE, TRUE, 0);
	(void)sprintf(str, "%s : ", _("Y Margin"));
	label = gtk_label_new(str);
	y_margin_input = gtk_spin_button_new_with_range(0, canvas->height, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(y_margin_input), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(y_margin_input), canvas->height * 0.05);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), y_margin_input, TRUE, TRUE, 0);
	(void)sprintf(str, "%s : ", _("Cell X Distance"));
	label = gtk_label_new(str);
	cell_x_distance = gtk_spin_button_new_with_range(0, canvas->width, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(cell_x_distance), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(cell_x_distance), canvas->width * 0.05);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), cell_x_distance, TRUE, TRUE, 0);
	(void)sprintf(str, "%s : ", _("Cell Y Distance"));
	label = gtk_label_new(str);
	cell_y_distance = gtk_spin_button_new_with_range(0, canvas->height, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(cell_y_distance), 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(cell_y_distance), canvas->height * 0.05);
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), cell_y_distance, TRUE, TRUE, 0);

	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),
		vbox, TRUE, TRUE, 0);
	gtk_widget_show_all(dialog);
	result = gtk_dialog_run(GTK_DIALOG(dialog));
	if(result == GTK_RESPONSE_OK)
	{
		InitializeCoimcFrame(&frame.frames,
			gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(width_input)),
			gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(height_input)),
			canvas->width,
			canvas->height,
			gtk_spin_button_get_value(GTK_SPIN_BUTTON(x_margin_input)),
			gtk_spin_button_get_value(GTK_SPIN_BUTTON(y_margin_input)),
			gtk_spin_button_get_value(GTK_SPIN_BUTTON(cell_x_distance)),
			gtk_spin_button_get_value(GTK_SPIN_BUTTON(cell_y_distance))
		);
		
		gtk_widget_destroy(dialog);

		dialog = gtk_dialog_new_with_buttons("Comic Frame",
			GTK_WINDOW(app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
			GTK_STOCK_OK, GTK_RESPONSE_OK,
			GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
			NULL
		);
		InitializeComicFrameWidget(&frame, gtk_dialog_get_content_area(GTK_DIALOG(dialog)), app);

		gtk_widget_show_all(dialog);
		if(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK)
		{
			LAYER *new_vector, *new_color;
			AdoptComicFrameToCanvas(&frame.frames, canvas, &new_vector, &new_color);
			AddComicFrameHistory(canvas, &frame.frames, new_vector, new_color, plug_in_name);
		}

		gtk_widget_destroy(dialog);
	}
	else
	{
		gtk_widget_destroy(dialog);
	}

	DeleteLayer(&back);

	return 0;
}

G_MODULE_EXPORT void Undo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	LAYER *target;
	gchar *layer_name;
	guint32 data_size;

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);
	target = SearchLayer(canvas->layer, layer_name);

	if(target == NULL)
	{
		g_free(layer_name);
		return;
	}
	DeleteLayer(&target);
	g_free(layer_name);

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	if(data_size == 0)
	{
		return;
	}
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);
	target = SearchLayer(canvas->layer, layer_name);

	if(target == NULL)
	{
		g_free(layer_name);
		return;
	}
	DeleteLayer(&target);
	g_free(layer_name);
}

G_MODULE_EXPORT void Redo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	MEMORY_STREAM image_stream = {NULL, 0, 0, 1};
	LAYER *vector_target;
	LAYER *color_target;
	LAYER *top;
	uint8 *data_point;
	gchar *layer_name;
	guint32 data_size;
	gint32 width, height, stride;
	uint8 *pixels;

	top = canvas->layer;
	while(top->next != NULL)
	{
		top = top->next;
	}

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);
	vector_target = CreateLayer(0, 0, canvas->width, canvas->height, 4,
		TYPE_VECTOR_LAYER, top, NULL, layer_name, canvas);

	if(vector_target == NULL)
	{
		g_free(layer_name);
		return;
	}
	g_free(layer_name);

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	if(data_size == 0)
	{
		color_target = NULL;
	}
	else
	{
		layer_name = (gchar*)g_malloc(data_size);
		(void)MemRead(layer_name, 1, data_size, &stream);
		color_target = CreateLayer(0, 0, canvas->width, canvas->height, 4,
			TYPE_NORMAL_LAYER, top, vector_target, layer_name, canvas);

		if(color_target == NULL)
		{
			g_free(layer_name);
			return;
		}
		g_free(layer_name);
	}

	data_point = &stream.buff_ptr[stream.data_point];
	data_point += ReadVectorLineData(data_point, vector_target);
	vector_target->layer_data.vector_layer_p->flags |= VECTOR_LAYER_RASTERIZE_ALL;
	RasterizeVectorLayer(canvas, vector_target, vector_target->layer_data.vector_layer_p);

	if(color_target != NULL)
	{
		pixels = ReadPNGStream(&stream, (stream_func_t)MemRead,
			&width, &height, &stride);
		(void)memcpy(color_target->pixels, pixels, stride * height);

		MemoryFree(pixels);
	}

	canvas->num_layer++;
	LayerViewAddLayer(vector_target, canvas->layer, canvas->app->layer_window.view, canvas->num_layer);
	if(color_target != NULL)
	{
		canvas->num_layer++;
		LayerViewAddLayer(color_target, canvas->layer, canvas->app->layer_window.view, canvas->num_layer);
	}

	canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_UNDER;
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

void PointerArrayAppend(POINTER_ARRAY* pointer_array, void* data)
{
	pointer_array->buffer[pointer_array->num_data] = data;
	pointer_array->num_data++;

	if(pointer_array->num_data == pointer_array->buffer_size)
	{
		size_t before_size = pointer_array->buffer_size;
		pointer_array->buffer_size += pointer_array->block_size;
		pointer_array->buffer = (void**)MemoryReallocate(
			pointer_array->buffer, pointer_array->buffer_size * sizeof(void*));
		(void)memset(&pointer_array->buffer[before_size], 0,
			pointer_array->block_size * sizeof(void*));
	}
}
