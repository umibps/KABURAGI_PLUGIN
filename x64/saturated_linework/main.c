// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include <math.h>
#include <zlib.h>
#include <libintl.h>
#include "../../plug_in.h"
#include "../../image_read_write.h"
#include "../../display.h"
#include "../../utils.h"
#include "../../memory.h"
#include "../../memory_stream.h"
#include "../../gui/GTK/gtk_widgets.h"

#ifndef M_PI
# define M_PI (3.1415926535897932384626433832795)
#endif

#define _(STR) gettext(STR)

typedef enum _eSATURATED_LINEWORK_TYPE
{
	SATURATED_LINEWORK_TYPE_CIRCULAR,
	SATURATED_LINEWORK_TYPE_SWIRL,
	SATURATED_LINEWORK_TYPE_PARALLEL_LINES
} eSATURATED_LINEWORK_TYPE;

typedef struct _SATURATED_LINEWORK
{
	LAYER *target;
	LAYER *draw;
	uint8 *before_image;
	FLOAT_T start_x, start_y;
	FLOAT_T end_x, end_y;
	eSATURATED_LINEWORK_TYPE linework_type;
	uint8 line_color[4];
	FLOAT_T line_width;
	FLOAT_T shape_ratio;
	FLOAT_T start_alpha;
	FLOAT_T end_alpha;
	FLOAT_T random_alpha;
	int random_seed;

	union
	{
		struct
		{
			FLOAT_T circle_ratio;
			FLOAT_T angle_step;
			FLOAT_T size;
			FLOAT_T random_size;
			FLOAT_T random_start_distance;
			FLOAT_T random_angle;
		} circular;

		struct
		{
			FLOAT_T line_distance;
			FLOAT_T random_line_width;
			FLOAT_T random_line_distance;
			FLOAT_T random_angle;
			FLOAT_T start_density;
			FLOAT_T end_density;
		} parallel_lines;
	} detail;
} SATURATED_LINEWORK;

typedef struct _SATURATED_LINEWORK_WIDGET
{
	SATURATED_LINEWORK *linework;
	GtkWidget *dialog;
	GtkWidget *main_box;
	GtkWidget *detail_box;
	GtkWidget *drawing_area;
	GtkWidget *linework_type;
	GtkAdjustment *line_width_adjustment;
	GtkWidget *line_color_button;
	GtkAdjustment *start_alpha_adjustment;
	GtkAdjustment *end_alpha_adjustment;
	GtkAdjustment *random_alpha_adjustment;
	GtkAdjustment *random_seed_adjustment;

	GtkWidget *specification_box;
	union
	{
		struct
		{
			GtkAdjustment *circle_ratio_adjustment;
			GtkAdjustment *angle_step_adjustment;
			GtkAdjustment *size_adjustment;
			GtkAdjustment *random_size_adjustment;
			GtkAdjustment *random_start_adjustment;
			GtkAdjustment *random_angle_adjustment;
		} circular;

		struct
		{
			GtkAdjustment *line_distance_adjustment;
			GtkAdjustment *random_line_distance_adjustment;
			GtkAdjustment *random_line_width_adjustment;
			GtkAdjustment *random_angle_adjustment;
			GtkAdjustment *start_density_adjustment;
			GtkAdjustment *end_density_adjustment;
		} parallel_lines;
	} detail;
} SATURATED_LINEWORK_WIDGET;

static gboolean DisplaySaturatedLineworkDrawingArea(GtkWidget* widget, GdkEventExpose* event_info, SATURATED_LINEWORK_WIDGET* linework_widget);
static gboolean SaturatedLineworkDrawingAreaButtonPress(GtkWidget* widget, GdkEventButton* event_info, SATURATED_LINEWORK_WIDGET* linework_widget);
static gboolean SaturatedLineworkDrawingAreaMotion(GtkWidget* widget, GdkEventMotion* event_info, SATURATED_LINEWORK_WIDGET* linework_widget);
static gboolean SaturatedLineworkDrawingAreaButtonRelease(GtkWidget* widget, GdkEventButton* event_info, SATURATED_LINEWORK_WIDGET* linework_widget);
static void SaturatedLineworkDrawingAreaChangeSize(GtkWidget* drawing_area, GtkAllocation* allocation, SATURATED_LINEWORK_WIDGET* linework_widget);
static void SaturatedLineworkWidgetAdopt(SATURATED_LINEWORK_WIDGET* linework_widget);

static void InitializeSaturatedLinework(SATURATED_LINEWORK* linework, LAYER* target)
{
#define DEFAULT_LINE_WIDTH 3
#define DEFAULT_ALPHA 1
#define DEFAULT_ANGLE_STEP 10
#define DEFAULT_SIZE 10
#define DEFAULT_START_DISTANCE 0
#define DEFAULT_RANDOM_ANGLE (0)
#define DEFAULT_CIRCLE_RATIO 1

	(void)memset(linework, 0, sizeof(*linework));

	linework->target = target;
	linework->before_image = (uint8*)MEM_ALLOC_FUNC(target->stride * target->height);
	(void)memcpy(linework->before_image, target->pixels, target->stride * target->height);

	linework->draw = CreateLayer(0, 0, target->width, target->height, 4, TYPE_NORMAL_LAYER, NULL, NULL, "", target->window);

	linework->line_width = DEFAULT_LINE_WIDTH;
	linework->start_alpha = linework->end_alpha = DEFAULT_ALPHA;
	linework->line_color[3] = 0xFF;

	linework->detail.circular.circle_ratio = DEFAULT_CIRCLE_RATIO;
	linework->detail.circular.angle_step = DEFAULT_ANGLE_STEP;
	linework->detail.circular.size = DEFAULT_SIZE;
	linework->detail.circular.random_start_distance = DEFAULT_START_DISTANCE;
	linework->detail.circular.random_angle = DEFAULT_RANDOM_ANGLE;

#undef DEFAULT_RANDOM_ANGLE
}

static void ReleaseSaturatedLinework(SATURATED_LINEWORK* linework)
{
	DeleteLayer(&linework->draw);
	MEM_FREE_FUNC(linework->before_image);
}

static void SaturatedLineworkAdoptButtonClicked(GtkWidget* button, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	SaturatedLineworkWidgetAdopt(linework_widget);
}

static void MakeDetailControlWidget(SATURATED_LINEWORK_WIDGET* widget)
{
#define MAXIMUM_CIRCLE_RATIO 5
#define MINIMUM_CIRCLE_RATIO 0.1
#define DEFAULT_RANDOM_ANGLE 0
#define DEFAULT_RANDOM_START_DISTANCE 0

	GList *widget_list;
	GList *item;
	GtkWidget *child;
	GtkWidget *control;
	GtkAdjustment *adjustment;
	FLOAT_T value;
	FLOAT_T max_value, min_value;

	widget_list = gtk_container_get_children(GTK_CONTAINER(widget->specification_box));
	item = widget_list;
	while(item != NULL)
	{
		child = GTK_WIDGET(item->data);
		gtk_widget_destroy(child);
		item = item->next;
	}

	switch(widget->linework->linework_type)
	{
	case SATURATED_LINEWORK_TYPE_CIRCULAR:
	case SATURATED_LINEWORK_TYPE_SWIRL:
		widget->detail.circular.circle_ratio_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.circle_ratio, MINIMUM_CIRCLE_RATIO, MAXIMUM_CIRCLE_RATIO, 0.1, 0.1, 0.0));
		control = SpinScaleNew(adjustment, "Circle Ratio", 1);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.circular.size_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.size, 1, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Size", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.circular.angle_step_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.angle_step, 0, 360, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Angle Step", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.circular.random_size_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.random_size * 100, 0, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Size", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		
		widget->detail.circular.random_angle_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.random_angle * 100, 0, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Angle", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.circular.random_start_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.circular.random_start_distance * 100, 0, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Distance", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		break;
	case SATURATED_LINEWORK_TYPE_PARALLEL_LINES:
		if(widget->linework->target->width > widget->linework->target->height)
		{
			value = widget->linework->target->width * 0.05;
			max_value = widget->linework->target->width;
			min_value = widget->linework->target->width * 0.01;
		}
		else
		{
			value = widget->linework->target->height * 0.05;
			max_value = widget->linework->target->height;
			min_value = widget->linework->target->height * 0.01;
		}
		widget->detail.parallel_lines.line_distance_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(value, min_value, max_value, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Line Distance", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.parallel_lines.random_line_distance_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.parallel_lines.random_line_distance * 100, 0, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Line Distance", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.parallel_lines.random_line_width_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.parallel_lines.random_line_width * 100, 0, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Line Width", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		
		widget->detail.parallel_lines.random_angle_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.parallel_lines.random_angle, 0, 360, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Random Angle", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);

		widget->detail.parallel_lines.start_density_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.parallel_lines.start_density * 100, 10, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "Start Density", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		
		widget->detail.parallel_lines.end_density_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->detail.parallel_lines.end_density * 100, 10, 100, 1, 1, 0.0));
		control = SpinScaleNew(adjustment, "End Density", 0);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		break;
	}
}

static void OnChangeSaturatedLineworkType(GtkWidget* widget, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	linework_widget->linework->linework_type =
		(eSATURATED_LINEWORK_TYPE)gtk_combo_box_get_active(GTK_COMBO_BOX(widget));
	MakeDetailControlWidget(linework_widget);
	gtk_widget_show_all(linework_widget->specification_box);
}

static void MakeDetailSaturatedLineworkWidget(SATURATED_LINEWORK_WIDGET* widget, GtkWidget* box)
{
#define MINIMUM_SIZE 0.5
#define MINIMUM_LINE_WIDTH 0.5
#define MAXIMUM_LINE_WIDTH 100
#define MAXIMUM_DENSITY 1000
#define MINIMUM_DENSITY 5
#define MAXIMUM_ANGLE 360

	GtkAdjustment *adjustment;
	GtkWidget *control;
	GtkWidget *hbox;
	GtkWidget *label;
	GdkColor color;

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Hatching Type : ");
#if GTK_MAJAOR_VERSION <= 2
	control =
		gtk_combo_box_new_text();
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Circluar");
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Swirl");
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Parallel Lines");
#else
	control =
		gtk_combo_box_text_new();
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Circluar");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Swirl");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Parallel Lines");
#endif
	widget->linework_type = control;
	gtk_combo_box_set_active(GTK_COMBO_BOX(control),
		widget->linework->linework_type);
	(void)g_signal_connect(G_OBJECT(control), "changed", G_CALLBACK(OnChangeSaturatedLineworkType), widget);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);
	
	widget->line_width_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->line_width, MINIMUM_LINE_WIDTH, MAXIMUM_LINE_WIDTH, 1.0, 1.0, 0.0));
	control = SpinScaleNew(adjustment, "Line Width", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Line Color : ");
	color.red = widget->linework->line_color[0] | (widget->linework->line_color[0] << 8);
	color.green = widget->linework->line_color[1] | (widget->linework->line_color[1] << 8);
	color.blue = widget->linework->line_color[2] | (widget->linework->line_color[2] << 8);
	widget->line_color_button = control = gtk_color_button_new_with_color(&color);
	gtk_color_button_set_use_alpha(GTK_COLOR_BUTTON(control), TRUE);
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON(control),
		widget->linework->line_color[3] | (widget->linework->line_color[3] << 8));
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	widget->start_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->start_alpha * 255, 0, 255, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Start Alpha", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->end_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->end_alpha * 255, 0, 255, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "End Alpha", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->random_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->random_alpha, 0, 100, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Random Alpha", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->specification_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), widget->specification_box, FALSE, FALSE, 0);
	MakeDetailControlWidget(widget);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Random Seed : ");
	widget->random_seed_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->linework->random_seed,
			0, INT_MAX, 1.0, 1.0, 0.0));
	control = gtk_spin_button_new(adjustment, 0, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	control = gtk_button_new_with_label("Adopt");
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(SaturatedLineworkAdoptButtonClicked), widget);
	gtk_box_pack_start(GTK_BOX(box), control, FALSE, FALSE, 0);
}

void MakeSaturatedLineworkWidget(
	SATURATED_LINEWORK_WIDGET* widget
)
{
#define MINIMUM_PREVIEW_SIZE 400
	GtkWidget *hbox;
	GtkWidget *scrolled_window;
	widget->dialog = gtk_dialog_new_with_buttons("Saturated Linework",
		GTK_WINDOW(widget->linework->target->window->app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_STOCK_OK, GTK_RESPONSE_OK,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		NULL
	);

	widget->main_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(widget->dialog))),
		widget->main_box, TRUE, TRUE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(widget->main_box), hbox, TRUE, TRUE, 0);

	widget->drawing_area = gtk_drawing_area_new();
	gtk_widget_set_events(widget->drawing_area,
		GDK_EXPOSURE_MASK | GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK
			| GDK_POINTER_MOTION_HINT_MASK | GDK_BUTTON_RELEASE_MASK
	);

#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "expose_event", G_CALLBACK(DisplaySaturatedLineworkDrawingArea), widget);
#else
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "draw", G_CALLBACK(DisplaySaturatedLineworkDrawingArea), widget);
#endif
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "button_press_event",
		G_CALLBACK(SaturatedLineworkDrawingAreaButtonPress), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "motion_notify_event",
		G_CALLBACK(SaturatedLineworkDrawingAreaMotion), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "button_release_event",
		G_CALLBACK(SaturatedLineworkDrawingAreaButtonRelease), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "size_allocate",
		G_CALLBACK(SaturatedLineworkDrawingAreaChangeSize), widget);
	gtk_widget_set_size_request(widget->drawing_area, MINIMUM_PREVIEW_SIZE, MINIMUM_PREVIEW_SIZE);
	gtk_box_pack_start(GTK_BOX(hbox), widget->drawing_area, TRUE, TRUE, 2);

	scrolled_window = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_window), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	widget->detail_box = gtk_vbox_new(FALSE, 0);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scrolled_window), widget->detail_box);
	gtk_box_pack_start(GTK_BOX(hbox), scrolled_window, TRUE, TRUE, 0);

	MakeDetailSaturatedLineworkWidget(widget, widget->detail_box);
}

void AdoptSaturatedLineworkToTargetLayer(
	SATURATED_LINEWORK* linework
)
{
	cairo_surface_t *surface;

	cairo_save(linework->target->cairo_p);

	(void)memcpy(linework->target->pixels, linework->before_image,
		linework->target->stride * linework->target->height);
	(void)memset(linework->draw->pixels, 0,
		linework->draw->stride * linework->draw->height);

	srand(linework->random_seed);
	cairo_identity_matrix(linework->draw->cairo_p);

	if(linework->linework_type == SATURATED_LINEWORK_TYPE_CIRCULAR)
	{
		FLOAT_T distance;
		FLOAT_T dx, dy;
		FLOAT_T draw_x, draw_y;
		FLOAT_T angle_rate;
		FLOAT_T current_alpha;
		FLOAT_T alpha_rate;
		FLOAT_T radian;
		FLOAT_T size_angle;
		FLOAT_T r;
		FLOAT_T alpha;
		FLOAT_T start_circle_angle;
		FLOAT_T line_end_point[3][2];
		FLOAT_T line_length;
		FLOAT_T line_extent_angle;
		FLOAT_T const_sin_value;
		FLOAT_T const_cos_value;
		cairo_pattern_t *pattern;

		dx = linework->start_x - linework->end_x;
		dy = linework->start_y - linework->end_y;

		distance = sqrt(dx * dx + dy * dy);
		angle_rate = linework->detail.circular.angle_step * M_PI / 180.0;
		alpha_rate = (linework->end_alpha - linework->start_alpha) / distance;
		current_alpha = linework->start_alpha;
		start_circle_angle = atan2(dy, dx);
		const_sin_value = sin(start_circle_angle + M_PI);
		const_cos_value = cos(start_circle_angle + M_PI);
		size_angle = angle_rate * linework->detail.circular.size * 0.01;
		line_length = sqrt(linework->target->width * linework->target->width
			+ linework->target->height * linework->target->height) * 1.5;

		r = 0;
		while(r < 2 * M_PI)
		{
			FLOAT_T start_distance;
			FLOAT_T sin_value, cos_value;
			FLOAT_T original_x, original_y;
			radian = r + start_circle_angle + angle_rate
				* ((- linework->detail.circular.random_angle * 0.5) + rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_angle);
			start_distance = distance + distance * ((- linework->detail.circular.random_start_distance * 0.5)
				+ rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_start_distance);
			sin_value = sin(radian);
			cos_value = cos(radian);
			original_x = start_distance * cos_value * linework->detail.circular.circle_ratio;
			original_y = start_distance * sin_value;
			draw_x = linework->start_x + original_x * const_cos_value - original_y * const_sin_value;
			draw_y = linework->start_y + original_x * const_sin_value + original_y * const_cos_value;
			radian = atan2(draw_y - linework->start_y, draw_x - linework->start_x);
			sin_value = sin(radian),	cos_value = cos(radian);
			line_end_point[1][0] = draw_x + cos_value * line_length;
			line_end_point[1][1] = draw_y + sin_value * line_length;
			alpha = 1 - (rand() / (FLOAT_T)RAND_MAX * linework->random_alpha);
			pattern = cairo_pattern_create_linear(draw_x, draw_y, line_end_point[1][0], line_end_point[1][1]);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_pattern_add_color_stop_rgba(pattern, 0, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[1] * DIV_PIXEL,
#else
			cairo_pattern_add_color_stop_rgba(pattern, 0, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * linework->start_alpha * alpha);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_pattern_add_color_stop_rgba(pattern, 1, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[1] * DIV_PIXEL,
#else
			cairo_pattern_add_color_stop_rgba(pattern, 1, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * linework->end_alpha * alpha);

			cairo_set_source(linework->draw->cairo_p, pattern);
			line_extent_angle = size_angle * (1 - rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_size);
			sin_value = sin(radian + line_extent_angle),	cos_value = cos(radian + line_extent_angle);
			line_end_point[0][0] = draw_x + cos_value * line_length;
			line_end_point[0][1] = draw_y + sin_value * line_length;
			sin_value = sin(radian - line_extent_angle),	cos_value = cos(radian - line_extent_angle);
			line_end_point[2][0] = draw_x + cos_value * line_length;
			line_end_point[2][1] = draw_y + sin_value * line_length;
			cairo_move_to(linework->draw->cairo_p, draw_x, draw_y);
			cairo_line_to(linework->draw->cairo_p, line_end_point[0][0], line_end_point[0][1]);
			cairo_line_to(linework->draw->cairo_p, line_end_point[1][0], line_end_point[1][1]);
			cairo_line_to(linework->draw->cairo_p, line_end_point[2][0], line_end_point[2][1]);
			cairo_close_path(linework->draw->cairo_p);
			cairo_fill(linework->draw->cairo_p);
			cairo_pattern_destroy(pattern);
			r += angle_rate;
		}
	}
	else if(linework->linework_type == SATURATED_LINEWORK_TYPE_SWIRL)
	{
		FLOAT_T distance;
		FLOAT_T dx, dy;
		FLOAT_T draw_x, draw_y;
		FLOAT_T angle_rate;
		FLOAT_T current_alpha;
		FLOAT_T alpha_rate;
		FLOAT_T radian;
		FLOAT_T size_angle;
		FLOAT_T r;
		FLOAT_T alpha;
		FLOAT_T start_circle_angle;
		FLOAT_T line_end_point[3][2];
		FLOAT_T line_length;
		FLOAT_T line_extent_angle;
		FLOAT_T const_sin_value;
		FLOAT_T const_cos_value;
		cairo_pattern_t *pattern;

		dx = linework->start_x - linework->end_x;
		dy = linework->start_y - linework->end_y;

		distance = sqrt(dx * dx + dy * dy);
		angle_rate = linework->detail.circular.angle_step * M_PI / 180.0;
		alpha_rate = (linework->end_alpha - linework->start_alpha) / distance;
		current_alpha = linework->start_alpha;
		start_circle_angle = atan2(dy, dx);
		const_sin_value = sin(start_circle_angle + M_PI);
		const_cos_value = cos(start_circle_angle + M_PI);
		size_angle = angle_rate * linework->detail.circular.size * 0.01;
		line_length = sqrt(linework->target->width * linework->target->width
			+ linework->target->height * linework->target->height) * 1.5;

		r = 0;
		while(r < 2 * M_PI)
		{
			FLOAT_T start_distance;
			FLOAT_T sin_value, cos_value;
			FLOAT_T original_x, original_y;
			radian = r + start_circle_angle + angle_rate
				* ((- linework->detail.circular.random_angle * 0.5) + rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_angle);
			start_distance = distance + distance * ((- linework->detail.circular.random_start_distance * 0.5)
				+ rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_start_distance);
			sin_value = sin(radian);
			cos_value = cos(radian);
			original_x = start_distance * cos_value * linework->detail.circular.circle_ratio;
			original_y = start_distance * sin_value;
			draw_x = linework->start_x + original_x * const_cos_value - original_y * const_sin_value;
			draw_y = linework->start_y + original_x * const_sin_value + original_y * const_cos_value;
			line_end_point[1][0] = draw_x + cos_value * line_length;
			line_end_point[1][1] = draw_y + sin_value * line_length;
			alpha = 1 - (rand() / (FLOAT_T)RAND_MAX * linework->random_alpha);
			pattern = cairo_pattern_create_linear(draw_x, draw_y, line_end_point[1][0], line_end_point[1][1]);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_pattern_add_color_stop_rgba(pattern, 0, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[1] * DIV_PIXEL,
#else
			cairo_pattern_add_color_stop_rgba(pattern, 0, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * linework->start_alpha * alpha);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_pattern_add_color_stop_rgba(pattern, 1, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[1] * DIV_PIXEL,
#else
			cairo_pattern_add_color_stop_rgba(pattern, 1, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * linework->end_alpha * alpha);

			cairo_set_source(linework->draw->cairo_p, pattern);
			line_extent_angle = size_angle * (1 - rand() / (FLOAT_T)RAND_MAX * linework->detail.circular.random_size);
			sin_value = sin(radian + line_extent_angle),	cos_value = cos(radian + line_extent_angle);
			line_end_point[0][0] = draw_x + cos_value * line_length;
			line_end_point[0][1] = draw_y + sin_value * line_length;
			sin_value = sin(radian - line_extent_angle),	cos_value = cos(radian - line_extent_angle);
			line_end_point[2][0] = draw_x + cos_value * line_length;
			line_end_point[2][1] = draw_y + sin_value * line_length;
			cairo_move_to(linework->draw->cairo_p, draw_x, draw_y);
			cairo_line_to(linework->draw->cairo_p, line_end_point[0][0], line_end_point[0][1]);
			cairo_line_to(linework->draw->cairo_p, line_end_point[1][0], line_end_point[1][1]);
			cairo_line_to(linework->draw->cairo_p, line_end_point[2][0], line_end_point[2][1]);
			cairo_close_path(linework->draw->cairo_p);
			cairo_fill(linework->draw->cairo_p);
			cairo_pattern_destroy(pattern);
			r += angle_rate;
		}
	}
	else if(linework->linework_type == SATURATED_LINEWORK_TYPE_PARALLEL_LINES)
	{
		FLOAT_T line_length;
		FLOAT_T distance;
		FLOAT_T draw_x, draw_y;
		FLOAT_T step_x,	step_y;
		FLOAT_T sin_value,	cos_value;
		FLOAT_T const_sin_value,	const_cos_value;
		FLOAT_T angle;
		FLOAT_T current_angle;
		FLOAT_T current_density;
		FLOAT_T density_step;
		FLOAT_T next_distance;

		line_length = sqrt(linework->target->width * linework->target->width
			+ linework->target->height * linework->target->height) * 1.5;
		angle = atan2(linework->end_y - linework->start_y, linework->end_x - linework->start_x);
		const_sin_value = sin(angle + M_PI * 0.5),	const_cos_value =  cos(angle + M_PI * 0.5);
		step_x = linework->detail.parallel_lines.line_distance * const_cos_value;
		step_y = linework->detail.parallel_lines.line_distance * const_sin_value;
		density_step = (linework->detail.parallel_lines.end_density - linework->detail.parallel_lines.start_density) / line_length;

		for(distance=0, draw_x = linework->start_x, draw_y = linework->start_y,
			current_density = linework->detail.parallel_lines.start_density; distance<line_length;)
		{
			current_angle = angle + ((- linework->detail.parallel_lines.random_angle * 0.5)
				+ rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_angle);
			sin_value = sin(current_angle),	cos_value = cos(current_angle);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_set_source_rgba(linework->draw->cairo_p, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[0] * DIV_PIXEL,
#else
			cairo_set_source_rgba(linework->draw->cairo_p, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * (1 - (rand() / (FLOAT_T)RAND_MAX * linework->random_alpha)));
			cairo_set_line_width(linework->draw->cairo_p,
				linework->line_width * (1 - (rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_line_width)));
			cairo_move_to(linework->draw->cairo_p, draw_x - cos_value * line_length, draw_y - sin_value * line_length);
			cairo_line_to(linework->draw->cairo_p, draw_x + cos_value * line_length, draw_y + sin_value * line_length);
			cairo_stroke(linework->draw->cairo_p);
			next_distance = (1 - (rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_line_distance)) * current_density;
			current_density += density_step;
			draw_x += step_x * next_distance,	draw_y += step_y * next_distance;
			distance += linework->detail.parallel_lines.line_distance * next_distance;
		}

		for(distance=0, draw_x = linework->start_x, draw_y = linework->start_y,
			current_density = linework->detail.parallel_lines.start_density; distance<line_length;)
		{
			current_angle = angle + ((- linework->detail.parallel_lines.random_angle * 0.5)
				+ rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_angle);
			sin_value = sin(current_angle),	cos_value = cos(current_angle);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
			cairo_set_source_rgba(linework->draw->cairo_p, linework->line_color[2] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[0] * DIV_PIXEL,
#else
			cairo_set_source_rgba(linework->draw->cairo_p, linework->line_color[0] * DIV_PIXEL,
				linework->line_color[1] * DIV_PIXEL, linework->line_color[2] * DIV_PIXEL,
#endif
					linework->line_color[3] * DIV_PIXEL * (1 - (rand() / (FLOAT_T)RAND_MAX * linework->random_alpha)));
			cairo_set_line_width(linework->draw->cairo_p,
				linework->line_width * (1 - (rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_line_width)));
			cairo_move_to(linework->draw->cairo_p, draw_x - cos_value * line_length, draw_y - sin_value * line_length);
			cairo_line_to(linework->draw->cairo_p, draw_x + cos_value * line_length, draw_y + sin_value * line_length);
			cairo_stroke(linework->draw->cairo_p);
			next_distance = (1 - (rand() / (FLOAT_T)RAND_MAX * linework->detail.parallel_lines.random_line_distance)) * current_density;
			current_density += density_step;
			draw_x -= step_x * next_distance,	draw_y -= step_y * next_distance;
			distance += linework->detail.parallel_lines.line_distance * next_distance;
		}
	}


	(void)memcpy(linework->target->pixels, linework->before_image, linework->target->window->pixel_buf_size);

	if((linework->target->window->flags & DRAW_WINDOW_HAS_SELECTION_AREA) == 0)
	{
		surface = linework->draw->surface_p;
	}
	else
	{
		surface = linework->target->window->temp_layer->surface_p;
		(void)memset(linework->target->window->temp_layer->pixels, 0, linework->target->window->pixel_buf_size);
		cairo_set_source_surface(linework->target->window->temp_layer->cairo_p,
			linework->draw->surface_p, 0, 0);
		cairo_set_operator(linework->target->window->temp_layer->cairo_p, CAIRO_OPERATOR_OVER);
		cairo_mask_surface(linework->target->window->temp_layer->cairo_p,
			linework->target->window->selection->surface_p, 0, 0);
	}

	cairo_set_source_surface(linework->target->cairo_p, surface, 0, 0);
	cairo_set_operator(linework->target->cairo_p, CAIRO_OPERATOR_OVER);
	cairo_paint(linework->target->cairo_p);

	if((linework->target->flags & LAYER_LOCK_OPACITY) != 0)
	{
		int i;

		for(i=0; i<linework->target->width * linework->target->height; i++)
		{
			uint8 alpha = linework->target->pixels[i*4+3];
			if(linework->target->pixels[i*4+0] > alpha) linework->target->pixels[i*4+0] = alpha;
			if(linework->target->pixels[i*4+1] > alpha) linework->target->pixels[i*4+1] = alpha;
			if(linework->target->pixels[i*4+2] > alpha) linework->target->pixels[i*4+2] = alpha;
		}
	}

	cairo_restore(linework->target->cairo_p);
}

static void SaturatedLineworkWidgetAdopt(SATURATED_LINEWORK_WIDGET* linework_widget)
{
	SATURATED_LINEWORK *linework = linework_widget->linework;
	GdkColor color;

	linework->linework_type = gtk_combo_box_get_active(GTK_COMBO_BOX(linework_widget->linework_type));
	gtk_color_button_get_color(GTK_COLOR_BUTTON(linework_widget->line_color_button), &color);
	linework->line_color[0] = (uint8)(color.red >> 8);
	linework->line_color[1] = (uint8)(color.green >> 8);
	linework->line_color[2] = (uint8)(color.blue >> 8);
	linework->line_color[3] = (uint8)(gtk_color_button_get_alpha(GTK_COLOR_BUTTON(linework_widget->line_color_button)) >> 8);
	linework->line_width = gtk_adjustment_get_value(linework_widget->line_width_adjustment);
	linework->start_alpha = gtk_adjustment_get_value(linework_widget->start_alpha_adjustment) * DIV_PIXEL;
	linework->end_alpha = gtk_adjustment_get_value(linework_widget->end_alpha_adjustment) * DIV_PIXEL;
	linework->random_alpha = gtk_adjustment_get_value(linework_widget->random_alpha_adjustment) * 0.01;
	linework->random_seed = (int)gtk_adjustment_get_value(linework_widget->random_seed_adjustment);

	switch(linework->linework_type)
	{
	case SATURATED_LINEWORK_TYPE_CIRCULAR:
	case SATURATED_LINEWORK_TYPE_SWIRL:
		linework->detail.circular.circle_ratio
			= gtk_adjustment_get_value(linework_widget->detail.circular.circle_ratio_adjustment);
		linework->detail.circular.size
			= linework->line_width;
		//	= gtk_adjustment_get_value(linework_widget->detail.circular.size_adjustment);
		linework->detail.circular.angle_step
			= gtk_adjustment_get_value(linework_widget->detail.circular.angle_step_adjustment);
		linework->detail.circular.random_size
			= gtk_adjustment_get_value(linework_widget->detail.circular.random_size_adjustment) * 0.01;
		linework->detail.circular.random_angle
			= gtk_adjustment_get_value(linework_widget->detail.circular.random_angle_adjustment) * 0.01;
		linework->detail.circular.random_start_distance
			= gtk_adjustment_get_value(linework_widget->detail.circular.random_start_adjustment) * 0.01;
		break;
	case SATURATED_LINEWORK_TYPE_PARALLEL_LINES:
		linework->detail.parallel_lines.line_distance
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.line_distance_adjustment);
		linework->detail.parallel_lines.random_line_distance
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.random_line_distance_adjustment) * 0.01;
		linework->detail.parallel_lines.random_line_width
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.random_line_width_adjustment) * 0.01;
		linework->detail.parallel_lines.random_angle
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.random_angle_adjustment) * 0.01;
		linework->detail.parallel_lines.start_density
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.start_density_adjustment) * 0.01;
		linework->detail.parallel_lines.end_density
			= gtk_adjustment_get_value(linework_widget->detail.parallel_lines.end_density_adjustment) * 0.01;
		break;
	}

	AdoptSaturatedLineworkToTargetLayer(linework);

	gtk_widget_queue_draw(linework_widget->drawing_area);
	linework->target->window->flags |= DRAW_WINDOW_UPDATE_ACTIVE_OVER;
	gtk_widget_queue_draw(linework->target->window->window);
}

static gboolean DisplaySaturatedLineworkDrawingArea(GtkWidget* widget, GdkEventExpose* event_info, SATURATED_LINEWORK_WIDGET* linework_widget)
{
#define UI_LINE_WIDTH 3
	DRAW_WINDOW *canvas;
	LAYER *layer;
	LAYER *blend_layer;
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	int blend_mode;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	canvas = linework_widget->linework->target->window;
	if(canvas->active_layer == canvas->layer)
	{
		(void)memcpy(canvas->mixed_layer->pixels, canvas->back_ground, canvas->pixel_buf_size);
	}
	else
	{
		(void)memcpy(canvas->mixed_layer->pixels, canvas->under_active->pixels, canvas->pixel_buf_size);
	}

	layer = canvas->active_layer;
	// 一番上のレイヤーに辿り着くまでループ
	while(layer != NULL)
	{
		// レイヤーセット内のレイヤーであれば
		if(layer->layer_set != NULL)
		{	// 全更新ならば
			if((canvas->flags & DRAW_WINDOW_UPDATE_ACTIVE_UNDER) != 0)
			{	// レイヤーセット内を更新
				MixLayerSet(layer, &layer, canvas);
			}	// 全更新ならば
				// if((window->flags & DRAW_WINDOW_UPDATE_ACTIVE_UNDER) != 0)
			else if(layer->layer_set == canvas->active_layer_set)
			{
				MixLayerSetActiveOver(layer, &layer, canvas);
			}	// else if(layer->layer_set == window->active_layer_set)
			else
			{
				layer = layer->layer_set;
			}
		}	// if(layer->layer_set != NULL)

		// 合成レイヤーと合成方法を一度記憶して
		blend_layer = layer;
		blend_mode = layer->layer_mode;

		// 非表示レイヤーになっていないことを確認
		if((blend_layer->flags & LAYER_FLAG_INVISIBLE) == 0)
		{	// もし、合成するレイヤーがアクティブレイヤーなら
			if(layer == canvas->active_layer)
			{
				if(layer->layer_type == TYPE_NORMAL_LAYER)
				{	// 通常レイヤーは
						// 作業レイヤーとアクティブレイヤーを一度合成してから下のレイヤーと合成
					(void)memcpy(canvas->temp_layer->pixels, layer->pixels, layer->stride*layer->height);
					canvas->layer_blend_functions[layer->layer_mode](linework_widget->linework->draw, canvas->temp_layer);
					blend_layer = canvas->temp_layer;
					blend_layer->alpha = layer->alpha;
					blend_layer->flags = layer->flags;
					blend_layer->prev = layer->prev;
				}
				else if(layer->layer_type == TYPE_VECTOR_LAYER)
				{	// ベクトルレイヤーは
						// レイヤーのラスタライズ処理を行なってから作業レイヤーと下のレイヤーを合成
					RasterizeVectorLayer(canvas, layer, layer->layer_data.vector_layer_p);
					if(canvas->work_layer->layer_mode != LAYER_BLEND_NORMAL)
					{
						canvas->layer_blend_functions[canvas->work_layer->layer_mode](canvas->work_layer, layer);
					}
				}
				else if(layer->layer_type == TYPE_TEXT_LAYER)
				{	// テキストレイヤーは
						// テキストの内容をラスタライズ処理してから下のレイヤーと合成
					RenderTextLayer(canvas, layer, layer->layer_data.text_layer_p);
				}

				while(layer->next != NULL && layer->next->layer_type == TYPE_ADJUSTMENT_LAYER)
				{
					if((layer->next->flags & LAYER_FLAG_INVISIBLE) != 0)
					{
						layer->next->layer_data.adjustment_layer_p->filter_func(
							layer->next->layer_data.adjustment_layer_p, layer->pixels, layer->next->pixels,
								layer->width * layer->height, layer);
					}
					layer->next->layer_data.adjustment_layer_p->update(
						layer->next->layer_data.adjustment_layer_p, layer, canvas->mixed_layer,
							0, 0, layer->width, layer->height);
					blend_layer = layer->next;
					layer = layer->next;
				}

				// サムネイル更新
				if(layer->widget != NULL)
				{
					UpdateLayerThumbnailWidget(layer);
				}
			}

			// 合成する対象と方法が確定したので合成を実行する
			canvas->layer_blend_functions[blend_mode](blend_layer, canvas->mixed_layer);
			// 合成したらデータを元に戻す
			canvas->temp_layer->alpha = 100;
			canvas->temp_layer->flags = 0;
			canvas->temp_layer->prev = NULL;
			cairo_set_operator(canvas->temp_layer->cairo_p, CAIRO_OPERATOR_OVER);
		}	// 非表示レイヤーになっていないことを確認
		// if((blend_layer->flags & LAYER_FLAG_INVISIBLE) == 0)

		// 次のレイヤーへ
		layer = layer->next;

		// 次に合成するレイヤーがアクティブレイヤーなら
		if(layer == canvas->active_layer)
		{	// アクティブレイヤーより下のレイヤーの合成データを更新
			(void)memcpy(canvas->under_active->pixels, canvas->mixed_layer->pixels, canvas->pixel_buf_size);
		}
	}	// 一番上のレイヤーに辿り着くまでループ
			// while(layer != NULL)

	{
		GtkAllocation widget_size;
		FLOAT_T zoom_rate;
		FLOAT_T x_margin, y_margin;
		cairo_matrix_t matrix;
		//cairo_set_source_surface(cairo_p, canvas->mixed_layer->surface_p, 0, 0);
#if GTK_MAJOR_VERSION <= 2
		widget_size = widget->allocation;
#else
		gtk_widget_get_allocation(widget, &widget_size);
#endif

		{
			FLOAT_T x_rate, y_rate;
			x_rate = (FLOAT_T)widget_size.width / linework_widget->linework->target->width;
			y_rate = (FLOAT_T)widget_size.height / linework_widget->linework->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - linework_widget->linework->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - linework_widget->linework->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}
		cairo_translate(cairo_p, x_margin, y_margin);
		pattern = cairo_pattern_create_for_surface(canvas->mixed_layer->surface_p);
		cairo_matrix_init_scale(&matrix, 1 / zoom_rate, 1 / zoom_rate);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_identity_matrix(cairo_p);
		cairo_pattern_destroy(pattern);

		cairo_set_line_width(cairo_p, UI_LINE_WIDTH);
		cairo_set_line_cap(cairo_p, CAIRO_LINE_CAP_ROUND);

		cairo_set_source_rgb(cairo_p, 0, 0, 0);
		cairo_move_to(cairo_p, x_margin + linework_widget->linework->start_x * zoom_rate,
			y_margin + linework_widget->linework->start_y * zoom_rate);
		cairo_line_to(cairo_p, x_margin + linework_widget->linework->end_x * zoom_rate,
			y_margin + linework_widget->linework->end_y * zoom_rate);
		cairo_stroke(cairo_p);
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static gboolean SaturatedLineworkDrawingAreaButtonPress(GtkWidget* widget, GdkEventButton* event_info, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	if(event_info->button == 1)
	{
		SATURATED_LINEWORK *linework = linework_widget->linework;
		GtkAllocation widget_size;
		FLOAT_T zoom_rate;
		FLOAT_T x_rate, y_rate;
		FLOAT_T x_margin, y_margin;

#if GTK_MAJOR_VERSION <= 2
		widget_size = widget->allocation;
#else
		gtk_widget_get_allocation(widget, &widget_size);
#endif

		{
			x_rate = (FLOAT_T)widget_size.width / linework_widget->linework->target->width;
			y_rate = (FLOAT_T)widget_size.height / linework_widget->linework->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - linework_widget->linework->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - linework_widget->linework->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		linework->start_x = (event_info->x - x_margin) / zoom_rate;
		linework->start_y = (event_info->y - y_margin) / zoom_rate;
	}

	return TRUE;
}

static gboolean SaturatedLineworkDrawingAreaMotion(GtkWidget* widget, GdkEventMotion* event_info, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	gdouble x, y;
	GdkModifierType state;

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

	if((state & GDK_BUTTON1_MASK) != 0)
	{
		SATURATED_LINEWORK *linework = linework_widget->linework;
		GtkAllocation widget_size;
		FLOAT_T x_rate, y_rate;
		FLOAT_T zoom_rate;
		FLOAT_T x_margin, y_margin;

#if GTK_MAJOR_VERSION <= 2
		widget_size = widget->allocation;
#else
		gtk_widget_get_allocation(widget, &widget_size);
#endif

		{
			x_rate = (FLOAT_T)widget_size.width / linework_widget->linework->target->width;
			y_rate = (FLOAT_T)widget_size.height / linework_widget->linework->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - linework_widget->linework->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - linework_widget->linework->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		linework->end_x = (x - x_margin) / zoom_rate;
		linework->end_y = (y - y_margin) / zoom_rate;
	}

	gtk_widget_queue_draw(widget);

	return TRUE;
}

static gboolean SaturatedLineworkDrawingAreaButtonRelease(GtkWidget* widget, GdkEventButton* event_info, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	if(event_info->button == 1)
	{
		SATURATED_LINEWORK *linework = linework_widget->linework;
		GtkAllocation widget_size;
		FLOAT_T x_rate, y_rate;
		FLOAT_T zoom_rate;
		FLOAT_T x_margin, y_margin;

#if GTK_MAJOR_VERSION <= 2
		widget_size = widget->allocation;
#else
		gtk_widget_get_allocation(widget, &widget_size);
#endif

		{
			x_rate = (FLOAT_T)widget_size.width / linework_widget->linework->target->width;
			y_rate = (FLOAT_T)widget_size.height / linework_widget->linework->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - linework_widget->linework->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - linework_widget->linework->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		linework->end_x = (event_info->x - x_margin) / zoom_rate;
		linework->end_y = (event_info->y - y_margin) / zoom_rate;

		SaturatedLineworkWidgetAdopt(linework_widget);

		gtk_widget_queue_draw(linework_widget->drawing_area);
	}

	return TRUE;
}

static void SaturatedLineworkDrawingAreaChangeSize(GtkWidget* drawing_area, GtkAllocation* allocation, SATURATED_LINEWORK_WIDGET* linework_widget)
{
	gtk_widget_queue_draw(drawing_area);
}

static void AddSaturatedLineworkHistory(
	DRAW_WINDOW* canvas,
	LAYER* target,
	uint8* before_pixels,
	uint8* after_pixels,
	const char* plug_in_name
)
{
	MEMORY_STREAM *stream = CreateMemoryStream(canvas->stride * canvas->height * 2);
	size_t data_size_point;
	size_t before_point;
	guint32 data_size;

	data_size = (guint32)strlen(target->name) + 1;
	(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
	(void)MemWrite(target->name, 1, data_size, stream);

	data_size_point = MemTell(stream);
	(void)MemSeek(stream, sizeof(data_size), SEEK_CUR);
	WritePNGStream(stream, (stream_func_t)MemWrite, NULL, before_pixels,
		target->width, target->height, target->stride, target->channel, 0, Z_DEFAULT_COMPRESSION);
	before_point = MemTell(stream);
	(void)MemSeek(stream, (long)data_size_point, SEEK_SET);
	data_size = (guint32)(before_point - data_size_point - sizeof(data_size));
	MemWrite(&data_size, sizeof(data_size), 1, stream);
	(void)MemSeek(stream, (long)before_point, SEEK_SET);

	data_size_point = MemTell(stream);
	(void)MemSeek(stream, sizeof(data_size), SEEK_CUR);
	WritePNGStream(stream, (stream_func_t)MemWrite, NULL, after_pixels,
		target->width, target->height, target->stride, target->channel, 0, Z_DEFAULT_COMPRESSION);
	before_point = MemTell(stream);
	(void)MemSeek(stream, (long)data_size_point, SEEK_SET);
	data_size = (guint32)(before_point - data_size_point - sizeof(data_size));
	MemWrite(&data_size, sizeof(data_size), 1, stream);
	(void)MemSeek(stream, (long)before_point, SEEK_SET);

	AddPlugInHistory(canvas, plug_in_name, stream->buff_ptr, stream->data_point);

	(void)DeleteMemoryStream(stream);
}

G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{
	SATURATED_LINEWORK linework;
	SATURATED_LINEWORK_WIDGET widget = {0};
	DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
	char str[1024];
	gint result;

	if(canvas == NULL)
	{
		return 0;
	}

	setlocale(LC_ALL, "");
	bindtextdomain("saturated_linework", "./lang");
	(void)sprintf(str, "saturated_linework_%s", setlocale(LC_COLLATE, NULL));
	textdomain("saturated_linework_JP");

	InitializeSaturatedLinework(&linework, canvas->active_layer);
	widget.linework = &linework;
	MakeSaturatedLineworkWidget(&widget);

	gtk_widget_show_all(widget.dialog);
	result = gtk_dialog_run(GTK_DIALOG(widget.dialog));
	if(result == GTK_RESPONSE_OK)
	{
		AddSaturatedLineworkHistory(canvas, linework.target, linework.before_image,
			linework.target->pixels, plug_in_name);
	}
	else
	{
		(void)memcpy(linework.target->pixels, linework.before_image, canvas->pixel_buf_size);
		canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_OVER;
		gtk_widget_queue_draw(canvas->window);
	}

	ReleaseSaturatedLinework(&linework);
	gtk_widget_destroy(widget.dialog);

	return 0;
}

G_MODULE_EXPORT void Undo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	MEMORY_STREAM image_stream = {NULL, 0, 0, 1};
	LAYER *target;
	gchar *layer_name;
	guint32 data_size;
	gint32 width, height, stride;
	uint8 *pixels;

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);
	target = SearchLayer(canvas->layer, layer_name);

	if(target == NULL)
	{
		g_free(layer_name);
		return;
	}

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	image_stream.buff_ptr = &stream.buff_ptr[stream.data_point];
	image_stream.data_size = data_size;
	pixels = ReadPNGStream(&stream, (stream_func_t)MemRead, &width, &height, &stride);
	(void)memcpy(target->pixels, pixels, height * stride);

	MemoryFree(pixels);
	g_free(layer_name);
}

G_MODULE_EXPORT void Redo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	MEMORY_STREAM image_stream = {NULL, 0, 0, 1};
	LAYER *target;
	gchar *layer_name;
	guint32 data_size;
	gint32 width, height, stride;
	uint8 *pixels;

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);
	target = SearchLayer(canvas->layer, layer_name);

	if(target == NULL)
	{
		g_free(layer_name);
		return;
	}

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	(void)MemSeek(&stream, data_size, SEEK_CUR);

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	image_stream.buff_ptr = &stream.buff_ptr[stream.data_point];
	image_stream.data_size = data_size;
	pixels = ReadPNGStream(&stream, (stream_func_t)MemRead, &width, &height, &stride);
	(void)memcpy(target->pixels, pixels, height * stride);

	MemoryFree(pixels);
	g_free(layer_name);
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
#  pragma comment(lib, "../tbb_debug.lib")
#  pragma comment(lib, "../tbb_preview_debug.lib")
#  pragma comment(lib, "../tbbmalloc_debug.lib")
#  pragma comment(lib, "../tbbproxy_debug.lib")
#  pragma comment(lib, "../tbbmalloc_proxy_debug.lib")
#  pragma comment(lib, "../BulletCollision_vs2008_debug.lib")
#  pragma comment(lib, "../BulletDynamics_vs2008_debug.lib")
#  pragma comment(lib, "../BulletSoftBody_vs2008_debug.lib")
#  pragma comment(lib, "../ConvexDecomposition_vs2008_debug.lib")
#  pragma comment(lib, "../LinearMath_vs2008_debug.lib")
#  pragma comment(lib, "../OpenGLSupport_vs2008_debug.lib")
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
#    pragma comment(lib, "../gtk_libsd.lib")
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
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../expat.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../freetype.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-2.0.lib")
#    pragma comment(lib, "../STATIC_LIB/giod.lib")
#    pragma comment(lib, "../STATIC_LIB/glibd.lib")
#    pragma comment(lib, "../STATIC_LIB/gmoduled.lib")
#    pragma comment(lib, "../STATIC_LIB/gobjectd.lib")
#    pragma comment(lib, "../STATIC_LIB/gthreadd.lib")
#    pragma comment(lib, "../gtk-win32-2.0.lib")
#    pragma comment(lib, "../intl.lib")
#    pragma comment(lib, "../libpng.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    pragma comment(lib, "../zlib.lib")
*/
#   else
#    pragma comment(lib, "../STATIC_LIB/libatk-1.0.a")
#    pragma comment(lib, "../STATIC_LIB/libcairo.a")
#    pragma comment(lib, "../STATIC_LIB/libcairo-gobject.a")
#    pragma comment(lib, "../STATIC_LIB/libcairo-script-interpreter.a")
#    pragma comment(lib, "../STATIC_LIB/libcharset.a")
#    pragma comment(lib, "../STATIC_LIB/libexpat.a")
#    pragma comment(lib, "../STATIC_LIB/libffi.a")
#    pragma comment(lib, "../STATIC_LIB/libfontconfig.a")
#    pragma comment(lib, "../STATIC_LIB/libfreetype.a")
#    pragma comment(lib, "../STATIC_LIB/libgailutil.a")
#    pragma comment(lib, "../STATIC_LIB/libgdk_pixbuf-2.0.a")
#    pragma comment(lib, "../STATIC_LIB/libgdk-win32-2.0.a")
#    pragma comment(lib, "../STATIC_LIB/libgio-2.0.a")
#    pragma comment(lib, "../STATIC_LIB/libglib-2.0.a")
#    pragma comment(lib, "../STATIC_LIB/libgmodule-2.0.a")
#    pragma comment(lib, "../gobject-2.0.lib")
#    pragma comment(lib, "../gthread-2.0.lib")
#    pragma comment(lib, "../gtk-win32-2.0.lib")
#    pragma comment(lib, "../intl.lib")
#    pragma comment(lib, "../libpng.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    pragma comment(lib, "../zlib.lib")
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
#     pragma comment(lib, "../libpng.lib")
#    else
#     pragma comment(lib, "../libpng.lib")
#    endif
#    pragma comment(lib, "../zlib.lib")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-3.0.lib")
#    pragma comment(lib, "../gio-2.0.lib")
#    pragma comment(lib, "../glib-2.0.lib")
#    pragma comment(lib, "../gmodule-2.0.lib")
#    pragma comment(lib, "../gobject-2.0.lib")
#    pragma comment(lib, "../gthread-2.0.lib")
#    pragma comment(lib, "../gtk-win32-3.0.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    pragma comment(lib, "../libgettextsrc-0-18-2.lib")
#    pragma comment(lib, "../libgettextpo-0.lib")
#    pragma comment(lib, "../libgettextlib-0-18-2.lib")
#    pragma comment(lib, "../libintl-8.lib")

#    pragma comment(lib, "../libatk-1.0-0.lib")
#    pragma comment(lib, "../libcairo-2.lib")
#    pragma comment(lib, "../libcairo-gobject-2.lib")
#    pragma comment(lib, "../libcairo-script-interpreter-2.lib")
#    pragma comment(lib, "../libcroco-0.6-3.lib")
#    pragma comment(lib, "../libffi-6.lib")
#    pragma comment(lib, "../libfontconfig-1.lib")
#    pragma comment(lib, "../libfreetype-6.lib")
#    pragma comment(lib, "../libgailutil-3-0.lib")
#    pragma comment(lib, "../libgdk_pixbuf-2.0-0.lib")
#    pragma comment(lib, "../libgdk-3-0.lib")
#    pragma comment(lib, "../libgio-2.0-0.lib")
#    pragma comment(lib, "../libglib-2.0-0.lib")
#    pragma comment(lib, "../libgmodule-2.0-0.lib")
#    pragma comment(lib, "../libgthread-2.0-0.lib")
#    pragma comment(lib, "../libgtk-3-0.lib")
#    pragma comment(lib, "../libjasper-1.lib")
#    pragma comment(lib, "../libjpeg-9.lib")
#    pragma comment(lib, "../liblzma-5.lib")
#    pragma comment(lib, "../libpango-1.0-0.lib")
#    pragma comment(lib, "../libpangocairo-1.0-0.lib")
#    pragma comment(lib, "../libpangoft2-1.0-0.lib")
#    pragma comment(lib, "../libpangowin32-1.0-0.lib")
#    pragma comment(lib, "../libpixman-1-0.lib")
#    pragma comment(lib, "../librsvg-2-2.lib")
#    pragma comment(lib, "../libtiff-5.lib")
#    pragma comment(lib, "../libxml2-2.lib")
#    pragma comment(lib, "../zdll.lib")

#   endif
#  endif
# else
#  ifdef _DEBUG
#   pragma comment(linker, "/NODEFAULTLIB:LIBCMTD")
#  else
//#   pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#  endif
#  if GTK_MAJOR_VERSION <= 2
#   pragma comment(lib, "../atk-1.0.lib")
#   pragma comment(lib, "../cairo.lib")
#   pragma comment(lib, "../expat.lib")
#   pragma comment(lib, "../fontconfig.lib")
#   pragma comment(lib, "../freetype.lib")
#   pragma comment(lib, "../gailutil.lib")
#   pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#   pragma comment(lib, "../gdk-win32-2.0.lib")
#   pragma comment(lib, "../gio-2.0.lib")
#   pragma comment(lib, "../glib-2.0.lib")
#   pragma comment(lib, "../gmodule-2.0.lib")
#   pragma comment(lib, "../gobject-2.0.lib")
#   pragma comment(lib, "../gthread-2.0.lib")
#   pragma comment(lib, "../gtk-win32-2.0.lib")
#   pragma comment(lib, "../intl.lib")
#   pragma comment(lib, "../libpng.lib")
#   pragma comment(lib, "../pango-1.0.lib")
#   pragma comment(lib, "../pangocairo-1.0.lib")
#   pragma comment(lib, "../pangoft2-1.0.lib")
#   pragma comment(lib, "../pangowin32-1.0.lib")
#   if defined(_M_X64) || defined(_M_IA64)
#    pragma comment(lib, "../zdll.lib")
#   else
#    pragma comment(lib, "../zlib.lib")
#   endif
#  else
#    pragma comment(lib, "../libpng15-15.lib")
#    pragma comment(lib, "../zlib.lib")
#    pragma comment(lib, "../libz.dll.a")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-3.0.lib")
#    pragma comment(lib, "../gio-2.0.lib")
#    pragma comment(lib, "../glib-2.0.lib")
#    pragma comment(lib, "../gmodule-2.0.lib")
#    pragma comment(lib, "../gobject-2.0.lib")
#    pragma comment(lib, "../gthread-2.0.lib")
#    pragma comment(lib, "../gtk-win32-3.0.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    pragma comment(lib, "../intl.lib")

#    pragma comment(lib, "../libatk-1.0-0.lib")
#    pragma comment(lib, "../libcairo.dll.a")
#    pragma comment(lib, "../libcairo-gobject.dll.a")
#    pragma comment(lib, "../libcairo-script-interpreter.dll.a")
#    pragma comment(lib, "../libcroco-0.6.dll.a")
#    pragma comment(lib, "../libffi.dll.a")
#    pragma comment(lib, "../libfontconfig.dll.a")
#    pragma comment(lib, "../libfreetype.dll.a")
#    pragma comment(lib, "../libgailutil-3.dll.a")
#    pragma comment(lib, "../libgdk_pixbuf-2.0.dll.a")
#    pragma comment(lib, "../libgdk-3.dll.a")
#    pragma comment(lib, "../libgio-2.0.dll.a")
#    pragma comment(lib, "../libglib-2.0.dll.a")
#    pragma comment(lib, "../libgmodule-2.0.dll.a")
#    pragma comment(lib, "../libgthread-2.0.dll.a")
#    pragma comment(lib, "../libgtk-3.dll.a")
#    pragma comment(lib, "../libjasper.dll.a")
#    pragma comment(lib, "../libjpeg.dll.a")
#    pragma comment(lib, "../liblzma.dll.a")
#    pragma comment(lib, "../libpango-1.0.dll.a")
#    pragma comment(lib, "../libpangocairo-1.0.dll.a")
#    pragma comment(lib, "../libpangoft2-1.0.dll.a")
#    pragma comment(lib, "../libpangowin32-1.0.dll.a")
#    pragma comment(lib, "../libpixman-1.dll.a")
#    pragma comment(lib, "../librsvg-2.dll.a")
#    pragma comment(lib, "../libtiff.dll.a")
#    pragma comment(lib, "../libtiffxx.dll.a")
#    pragma comment(lib, "../libxml2.dll.a")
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
