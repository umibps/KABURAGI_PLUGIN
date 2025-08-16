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

typedef enum _eCROSS_HATCHING_TYPE
{
	CROSS_HATCHING_TYPE_CIRCULAR,
	CROSS_HATCHING_TYPE_LINEAR
} eCROSS_HATCHING_TYPE;

typedef struct _CROSS_HATCHING
{
	LAYER *target;
	LAYER *draw;
	uint8 *before_image;
	FLOAT_T start_x, start_y;
	FLOAT_T end_x, end_y;
	eCROSS_HATCHING_TYPE hatching_type;
	int num_cross;
	int num_lines;
	int size;
	uint8 line_color[4];
	uint8 back_color[4];
	FLOAT_T line_width;
	FLOAT_T start_angle;
	FLOAT_T random_size;
	FLOAT_T random_angle;
	FLOAT_T ratio;
	FLOAT_T shape_ratio;
	FLOAT_T start_alpha;
	FLOAT_T end_alpha;
	FLOAT_T random_alpha;
	FLOAT_T start_density;
	FLOAT_T end_density;
	FLOAT_T random_density;
	int random_seed;

	union
	{
		struct
		{
			FLOAT_T circle_ratio;
		} circular;
	} detail;
} CROSS_HATCHING;

typedef struct _CROSS_HATCHING_WIDGET
{
	CROSS_HATCHING *hatching;
	GtkWidget *dialog;
	GtkWidget *main_box;
	GtkWidget *detail_box;
	GtkWidget *drawing_area;
	GtkWidget *hatching_type;
	GtkAdjustment *num_cross_adjustment;
	GtkAdjustment *num_line_adjustment;
	GtkAdjustment *size_adjustment;
	GtkAdjustment *line_width_adjustment;
	GtkWidget *line_color_button;
	GtkWidget *back_color_button;
	GtkAdjustment *start_angle_adjustment;
	GtkAdjustment *random_size_adjustment;
	GtkAdjustment *random_angle_adjustment;
	GtkAdjustment *ratio_adjustment;
	GtkAdjustment *shape_ratio_adjustment;
	GtkAdjustment *start_alpha_adjustment;
	GtkAdjustment *end_alpha_adjustment;
	GtkAdjustment *random_alpha_adjustment;
	GtkAdjustment *start_density_adjustment;
	GtkAdjustment *end_density_adjustment;
	GtkAdjustment *random_density_adjustment;
	GtkAdjustment *random_seed_adjustment;

	GtkWidget *specification_box;
	union
	{
		struct
		{
			GtkAdjustment *circle_ratio_adjustment;
		} circular;
	} detail;
} CROSS_HATCHING_WIDGET;

static gboolean DisplayCrossHatchingDrawingArea(GtkWidget* widget, GdkEventExpose* event_info, CROSS_HATCHING_WIDGET* hatching_widget);
static gboolean CrossHatchingDrawingAreaButtonPress(GtkWidget* widget, GdkEventButton* event_info, CROSS_HATCHING_WIDGET* hatching_widget);
static gboolean CrossHatchingDrawingAreaMotion(GtkWidget* widget, GdkEventMotion* event_info, CROSS_HATCHING_WIDGET* hatching_widget);
static gboolean CrossHatchingDrawingAreaButtonRelease(GtkWidget* widget, GdkEventButton* event_info, CROSS_HATCHING_WIDGET* hatching_widget);
static void CrossHatchingDrawingAreaChangeSize(GtkWidget* drawing_area, GtkAllocation* allocation, CROSS_HATCHING_WIDGET* hatching_widget);
static void CrossHatchingWidgetAdopt(CROSS_HATCHING_WIDGET* hatching_widget);

static void InitializeCrossHatching(CROSS_HATCHING* hatching, LAYER* target)
{
#define DEFAULT_NUM_CROSS 2
#define DEFAULT_NUM_LINE 3
#define DEFAULT_LINE_WIDTH 3
#define DEFAULT_ALPHA 1
#define MINIMUM_SIZE 10
#define DEFAULT_DENSITY 1
#define DEFAULT_RANDOM_ANGLE (2 * M_PI)
#define DEFAULT_CIRCLE_RATIO 1
	FLOAT_T value;

	(void)memset(hatching, 0, sizeof(*hatching));

	hatching->target = target;
	hatching->before_image = (uint8*)MEM_ALLOC_FUNC(target->stride * target->height);
	(void)memcpy(hatching->before_image, target->pixels, target->stride * target->height);

	hatching->draw = CreateLayer(0, 0, target->width, target->height, 4, TYPE_NORMAL_LAYER, NULL, NULL, "", target->window);

	hatching->num_cross = DEFAULT_NUM_CROSS;
	hatching->num_lines = DEFAULT_NUM_LINE;
	hatching->line_width = DEFAULT_LINE_WIDTH;
	hatching->start_alpha = hatching->end_alpha = DEFAULT_ALPHA;
	hatching->line_color[3] = 0xFF;

	value = sqrt(target->width * target->width + target->height * target->height) * 0.05;
	if(value < MINIMUM_SIZE)
	{
		value = MINIMUM_SIZE;
	}
	hatching->size = (int)value;

	hatching->start_density = hatching->end_density = DEFAULT_DENSITY;
	hatching->random_angle = DEFAULT_RANDOM_ANGLE;

	hatching->detail.circular.circle_ratio = DEFAULT_CIRCLE_RATIO;

#undef MINIMUM_SIZE
}

static void ReleaseCrossHatching(CROSS_HATCHING* hatching)
{
	DeleteLayer(&hatching->draw);
	MEM_FREE_FUNC(hatching->before_image);
}

static void CrossHatchingAdoptButtonClicked(GtkWidget* button, CROSS_HATCHING_WIDGET* hatching_widget)
{
	CrossHatchingWidgetAdopt(hatching_widget);
}

static void MakeDetailControlWidget(CROSS_HATCHING_WIDGET* widget)
{
#define MAXIMUM_CIRCLE_RATIO 5
#define MINIMUM_CIRCLE_RATIO 0.1
	GList *widget_list;
	GList *item;
	GtkWidget *child;
	GtkWidget *control;
	GtkAdjustment *adjustment;

	widget_list = gtk_container_get_children(GTK_CONTAINER(widget->specification_box));
	item = widget_list;
	while(item != NULL)
	{
		child = GTK_WIDGET(item->data);
		gtk_widget_destroy(child);
		item = item->next;
	}

	switch(widget->hatching->hatching_type)
	{
	case CROSS_HATCHING_TYPE_CIRCULAR:
		widget->detail.circular.circle_ratio_adjustment = adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->detail.circular.circle_ratio, MINIMUM_CIRCLE_RATIO, MAXIMUM_CIRCLE_RATIO, 0.1, 0.1, 0.0));
		control = SpinScaleNew(adjustment, "Circle Ratio", 1);
		gtk_box_pack_start(GTK_BOX(widget->specification_box), control, FALSE, FALSE, 0);
		break;
	}
}

static void OnChangeCrossHatchingType(GtkWidget* widget, CROSS_HATCHING_WIDGET* hatching_widget)
{
	hatching_widget->hatching->hatching_type =
		(eCROSS_HATCHING_TYPE)gtk_combo_box_get_active(GTK_COMBO_BOX(widget));
	MakeDetailControlWidget(hatching_widget);
	gtk_widget_show_all(hatching_widget->specification_box);
}

static void MakeDetailCrossHatchingWidget(CROSS_HATCHING_WIDGET* widget, GtkWidget* box)
{
#define MAXIMUM_NUM_CROSS 4
#define MINIMUM_NUM_CROSS 1
#define MAXIMUM_NUM_LINE 1024
#define MINIMUM_NUM_LINE 1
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
	FLOAT_T maximum;

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Hatching Type : ");
#if GTK_MAJAOR_VERSION <= 2
	control =
		gtk_combo_box_new_text();
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Circluar");
	gtk_combo_box_append_text(GTK_COMBO_BOX(control), "Linear");
#else
	control =
		gtk_combo_box_text_new();
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Circluar");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(control), "Linear");
#endif
	widget->hatching_type = control;
	gtk_combo_box_set_active(GTK_COMBO_BOX(control),
		widget->hatching->hatching_type);
	(void)g_signal_connect(G_OBJECT(control), "changed", G_CALLBACK(OnChangeCrossHatchingType), widget);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Number of Cross : ");
	widget->num_cross_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->num_cross,
			MINIMUM_NUM_CROSS, MAXIMUM_NUM_CROSS, 1.0, 1.0, 0.0));
	control = gtk_spin_button_new(adjustment, 0, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Number of Lines : ");
	widget->num_line_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->num_lines,
			MINIMUM_NUM_LINE, MAXIMUM_NUM_LINE, 1.0, 1.0, 0.0));
	control = gtk_spin_button_new(adjustment, 0, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	maximum = (int)sqrt(widget->hatching->target->width * widget->hatching->target->width
		+ widget->hatching->target->height * widget->hatching->target->height);
	widget->size_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->size, MINIMUM_SIZE, maximum, 1.0, 1.0, 0.0));
	control = SpinScaleNew(adjustment, "Size", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->line_width_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->line_width, MINIMUM_LINE_WIDTH, MAXIMUM_LINE_WIDTH, 1.0, 1.0, 0.0));
	control = SpinScaleNew(adjustment, "Line Width", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->start_angle_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new((widget->hatching->start_angle * 180) / M_PI, 0, MAXIMUM_ANGLE, 1.0, 1.0, 0.0));
	control = SpinScaleNew(adjustment, "Stat Angle", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->random_size_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->random_size, 0, 100, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Random Size", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->random_angle_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new((widget->hatching->random_angle * 180) / M_PI, 0, 360, 1.0, 1.0, 0.0));
	control = SpinScaleNew(adjustment, "Random Angle", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->ratio_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->ratio, -1, 1, 0.1, 0.1, 0.0));
	control = SpinScaleNew(adjustment, "Ratio", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Line Color : ");
	color.red = widget->hatching->line_color[0] | (widget->hatching->line_color[0] << 8);
	color.green = widget->hatching->line_color[1] | (widget->hatching->line_color[1] << 8);
	color.blue = widget->hatching->line_color[2] | (widget->hatching->line_color[2] << 8);
	widget->line_color_button = control = gtk_color_button_new_with_color(&color);
	gtk_color_button_set_use_alpha(GTK_COLOR_BUTTON(control), TRUE);
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON(control),
		widget->hatching->line_color[3] | (widget->hatching->line_color[3] << 8));
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Background Color : ");
	color.red = widget->hatching->back_color[0] | (widget->hatching->back_color[0] << 8);
	color.green = widget->hatching->back_color[1] | (widget->hatching->back_color[1] << 8);
	color.blue = widget->hatching->back_color[2] | (widget->hatching->back_color[2] << 8);
	widget->back_color_button = control = gtk_color_button_new_with_color(&color);
	gtk_color_button_set_use_alpha(GTK_COLOR_BUTTON(control), TRUE);
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON(control),
		widget->hatching->back_color[3] | (widget->hatching->back_color[3] << 8));
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	widget->start_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->start_alpha * 255, 0, 255, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Start Alpha", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->end_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->end_alpha * 255, 0, 255, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "End Alpha", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->random_alpha_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->random_alpha, 0, 100, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Random Alpha", 1);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->start_density_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->start_density * 100, MINIMUM_DENSITY, MAXIMUM_DENSITY, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Start Density", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->end_density_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->end_density * 100, MINIMUM_DENSITY, MAXIMUM_DENSITY, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "End Density", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);
	
	widget->random_density_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->random_density, 0, 100, 1, 1, 0.0));
	control = SpinScaleNew(adjustment, "Random Density", 0);
	gtk_box_pack_start(GTK_BOX(box), control, TRUE, TRUE, 0);

	widget->specification_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), widget->specification_box, FALSE, FALSE, 0);
	MakeDetailControlWidget(widget);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("Random Seed : ");
	widget->random_seed_adjustment = adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(widget->hatching->random_seed,
			0, INT_MAX, 1.0, 1.0, 0.0));
	control = gtk_spin_button_new(adjustment, 0, 0);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);

	control = gtk_button_new_with_label("Adopt");
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(CrossHatchingAdoptButtonClicked), widget);
	gtk_box_pack_start(GTK_BOX(box), control, FALSE, FALSE, 0);
}

void MakeCrossHatchingWidget(
	CROSS_HATCHING_WIDGET* widget
)
{
#define MINIMUM_PREVIEW_SIZE 400
	GtkWidget *hbox;
	GtkWidget *scrolled_window;
	widget->dialog = gtk_dialog_new_with_buttons("Cross Hatching",
		GTK_WINDOW(widget->hatching->target->window->app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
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
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "expose_event", G_CALLBACK(DisplayCrossHatchingDrawingArea), widget);
#else
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "draw", G_CALLBACK(DisplayCrossHatchingDrawingArea), widget);
#endif
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "button_press_event",
		G_CALLBACK(CrossHatchingDrawingAreaButtonPress), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "motion_notify_event",
		G_CALLBACK(CrossHatchingDrawingAreaMotion), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "button_release_event",
		G_CALLBACK(CrossHatchingDrawingAreaButtonRelease), widget);
	(void)g_signal_connect(G_OBJECT(widget->drawing_area), "size_allocate",
		G_CALLBACK(CrossHatchingDrawingAreaChangeSize), widget);
	gtk_widget_set_size_request(widget->drawing_area, MINIMUM_PREVIEW_SIZE, MINIMUM_PREVIEW_SIZE);
	gtk_box_pack_start(GTK_BOX(hbox), widget->drawing_area, TRUE, TRUE, 2);

	scrolled_window = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_window), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	widget->detail_box = gtk_vbox_new(FALSE, 0);
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scrolled_window), widget->detail_box);
	gtk_box_pack_start(GTK_BOX(hbox), scrolled_window, TRUE, TRUE, 0);

	MakeDetailCrossHatchingWidget(widget, widget->detail_box);
}

static void MakeCrossHatchingPattern(
	CROSS_HATCHING* hatching,
	cairo_t* cairo_info,
	int pattern_width,
	int pattern_height
)
{
	FLOAT_T distance;
	FLOAT_T x1, y1, y2;
	int i;

	cairo_set_source_rgba(cairo_info, hatching->back_color[0] * DIV_PIXEL,
		hatching->back_color[1] * DIV_PIXEL, hatching->back_color[2] * DIV_PIXEL, hatching->back_color[3] * DIV_PIXEL);
	cairo_rectangle(cairo_info, 0, 0, pattern_width, pattern_height);
	cairo_fill(cairo_info);

	cairo_set_source_rgba(cairo_info, hatching->line_color[0] * DIV_PIXEL,
		hatching->line_color[1] * DIV_PIXEL, hatching->line_color[2] * DIV_PIXEL, hatching->line_color[3] * DIV_PIXEL);
	cairo_set_line_width(cairo_info, hatching->line_width);

	if(1)
	{
		distance = (FLOAT_T)pattern_width / (hatching->num_lines + 1);
		for(i=0, x1=distance; i<hatching->num_lines; i++, x1 += distance)
		{
			cairo_move_to(cairo_info, x1, 0);
			cairo_line_to(cairo_info, x1, pattern_height);
			cairo_stroke(cairo_info);
		}
	}

	if(hatching->num_cross >= 2)
	{
		distance = (FLOAT_T)pattern_height / (hatching->num_lines + 1);
		for(i=0, y1=distance; i<hatching->num_lines; i++, y1 += distance)
		{
			cairo_move_to(cairo_info, 0, y1);
			cairo_line_to(cairo_info, pattern_width, y1);
			cairo_stroke(cairo_info);
		}
	}

	if(hatching->num_cross >= 3)
	{
		FLOAT_T x_distance = (FLOAT_T)pattern_width / (hatching->num_lines + 1);
		FLOAT_T y_distance = (FLOAT_T)pattern_height / (hatching->num_lines + 1);

		for(i=0, x1 = x_distance, y2 = y_distance; i<=hatching->num_lines * 2;
				x1 += x_distance, y2 += y_distance, i++)
		{
			cairo_move_to(cairo_info, x1, 0);
			cairo_line_to(cairo_info, 0, y2);
			cairo_stroke(cairo_info);
		}
	}

	if(hatching->num_cross >= 4)
	{
		FLOAT_T x_distance = (FLOAT_T)pattern_width / (hatching->num_lines + 1);
		FLOAT_T y_distance = (FLOAT_T)pattern_height / (hatching->num_lines + 1);

		for(i=0, x1 = pattern_width - x_distance, y2 = y_distance; i<=hatching->num_lines * 2;
				x1 -= x_distance, y2 += y_distance, i++)
		{
			cairo_move_to(cairo_info, x1, 0);
			cairo_line_to(cairo_info, pattern_width, y2);
			cairo_stroke(cairo_info);
		}
	}
}

void AdoptCrossHatchingToTargetLayer(
	CROSS_HATCHING* hatching
)
{
	cairo_t *cairo_info;
	cairo_surface_t *surface;
	int pattern_width, pattern_height;

	if(hatching->ratio >= 0)
	{
		pattern_width = hatching->size;
		pattern_height = (int)(hatching->size - hatching->size * hatching->ratio); 
	}
	else
	{
		pattern_height = hatching->size;
		pattern_width = (int)(hatching->size - hatching->size * (-hatching->ratio));
	}

	surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pattern_width, pattern_height);
	cairo_info = cairo_create(surface);

	(void)memcpy(hatching->target->pixels, hatching->before_image,
		hatching->target->stride * hatching->target->height);
	(void)memset(hatching->draw->pixels, 0,
		hatching->draw->stride * hatching->draw->height);

	MakeCrossHatchingPattern(hatching, cairo_info, pattern_width, pattern_height);

	srand(hatching->random_seed);
	cairo_identity_matrix(hatching->draw->cairo_p);

	if(hatching->hatching_type == CROSS_HATCHING_TYPE_CIRCULAR)
	{
		FLOAT_T distance;
		FLOAT_T dx, dy;
		FLOAT_T draw_x, draw_y;
		FLOAT_T d = 0;
		FLOAT_T current_density;
		FLOAT_T density_rate;
		FLOAT_T current_alpha;
		FLOAT_T alpha_rate;
		FLOAT_T radian;
		FLOAT_T radian_rate;
		FLOAT_T r;
		FLOAT_T angle;
		FLOAT_T alpha;
		FLOAT_T size_random;
		FLOAT_T start_circle_angle;
		FLOAT_T current_circle_angle;
		cairo_matrix_t matrix;
		cairo_pattern_t *pattern;

		dx = hatching->start_x - hatching->end_x;
		dy = hatching->start_y - hatching->end_y;

		distance = sqrt(dx * dx + dy * dy);
		density_rate = (hatching->end_density - hatching->start_density) / distance;
		current_density = hatching->start_density;
		alpha_rate = (hatching->end_alpha - hatching->start_alpha) / distance;
		current_alpha = hatching->start_alpha;
		start_circle_angle = atan2(dy, dx);

		pattern = cairo_pattern_create_for_surface(surface);
		cairo_set_source(hatching->draw->cairo_p, pattern);

		do
		{
			FLOAT_T update;

			radian = 0;
			r = 2 * d * M_PI;
			if(r <= hatching->size * 0.25)
			{
				radian_rate = 2 * 3.15;
			}
			else
			{
				radian_rate = (2 * M_PI) / (r / (hatching->size / current_density));
			}
			current_circle_angle = start_circle_angle;
			do
			{
				FLOAT_T sin_value, cos_value;
				FLOAT_T original_x, original_y;
				sin_value = sin(radian);
				cos_value = cos(radian);
				original_x = d * cos_value * hatching->detail.circular.circle_ratio;
				original_y = d * sin_value;
				sin_value = sin(start_circle_angle + M_PI);
				cos_value = cos(start_circle_angle + M_PI);
				draw_x = hatching->start_x + original_x * cos_value - original_y * sin_value;
				draw_y = hatching->start_y + original_x * sin_value + original_y * cos_value;
				angle = radian + hatching->start_angle
					+ ((- hatching->random_angle * 0.5) + rand() / (FLOAT_T)RAND_MAX * hatching->random_angle);
				size_random = 1 - rand() / (FLOAT_T)RAND_MAX * hatching->random_size;
				cairo_matrix_init_translate(&matrix, - pattern_width * size_random * 0.5, - pattern_height * size_random * 0.5);
				cairo_matrix_rotate(&matrix, - angle);
				sin_value = sin(angle),	cos_value = cos(angle);
				cairo_matrix_translate(&matrix,  - (draw_x + sin_value * pattern_width * size_random - cos_value * pattern_height * size_random),
					- (draw_y - cos_value * pattern_height * size_random - sin_value * pattern_width * size_random));
				cairo_matrix_scale(&matrix, size_random, size_random);
				cairo_pattern_set_matrix(pattern, &matrix);
				alpha = current_alpha * (1 - (rand() / (FLOAT_T)RAND_MAX * hatching->random_alpha));
				cairo_paint_with_alpha(hatching->draw->cairo_p, alpha);
				radian += radian_rate;
				//current_circle_angle += radian_rate;
			} while(radian < 2 * M_PI);
			
			update = (hatching->size * 0.25) / current_density;
			d += update;
			current_density += density_rate * update * 2;
			current_alpha += alpha_rate * update;
		} while(d < distance);

		cairo_pattern_destroy(pattern);
	}
	else if(hatching->hatching_type == CROSS_HATCHING_TYPE_LINEAR)
	{
		FLOAT_T distance;
		FLOAT_T dx, dy;
		FLOAT_T d = 0;
		FLOAT_T current_density;
		FLOAT_T density_rate;
		FLOAT_T current_alpha;
		FLOAT_T alpha_rate;
		FLOAT_T angle;
		FLOAT_T alpha;
		FLOAT_T size_random;
		FLOAT_T direction_angle;
		FLOAT_T extend_angle;
		FLOAT_T range;
		FLOAT_T execute;
		FLOAT_T execute_rate;
		FLOAT_T step_x, step_y;
		FLOAT_T start_x, start_y;
		cairo_matrix_t matrix;
		cairo_pattern_t *pattern;

		dx = hatching->start_x - hatching->end_x;
		dy = hatching->start_y - hatching->end_y;

		distance = sqrt(dx * dx + dy * dy);
		density_rate = (hatching->end_density - hatching->start_density) / distance;
		current_density = hatching->start_density;
		alpha_rate = (hatching->end_alpha - hatching->start_alpha) / distance;
		current_alpha = hatching->start_alpha;
		direction_angle = atan2(dy, dx);
		range = sqrt(hatching->target->width * hatching->target->width
			+ hatching->target->height * hatching->target->height);
		step_x = - dx / distance, step_y = - dy / distance;

		pattern = cairo_pattern_create_for_surface(surface);
		cairo_set_source(hatching->draw->cairo_p, pattern);

		start_x = hatching->start_x, start_y = hatching->start_y;

		do
		{
			FLOAT_T update;
			FLOAT_T draw_x, draw_y;
			FLOAT_T sin_value, cos_value;

			extend_angle = direction_angle + M_PI * 0.5;
			execute_rate = (hatching->size * 0.25) / current_density;
			execute = 0;
			sin_value = sin(extend_angle);
			cos_value = cos(extend_angle);
			draw_x = start_x, draw_y = start_y;
			do
			{
				angle = direction_angle + hatching->start_angle
					+ ((- hatching->random_angle * 0.5) + rand() / (FLOAT_T)RAND_MAX * hatching->random_angle);
				size_random = 1 - rand() / (FLOAT_T)RAND_MAX * hatching->random_size;
				cairo_matrix_init_translate(&matrix, - pattern_width * size_random * 0.5, - pattern_height * size_random * 0.5);
				cairo_matrix_rotate(&matrix, - angle);
				//cairo_matrix_translate(&matrix,  - (hatching->start_x + d * cos(radian) - sin(angle) * pattern_width * size_random),
				//	- (hatching->start_y + d * sin(radian) - cos(angle) * pattern_height * size_random));
				cairo_matrix_translate(&matrix,  - (draw_x - sin(angle) * pattern_width * size_random),
					- draw_y/* - cos(angle) * pattern_height * size_random*/);
				cairo_matrix_scale(&matrix, size_random, size_random);
				cairo_pattern_set_matrix(pattern, &matrix);
				alpha = current_alpha * (1 - (rand() / (FLOAT_T)RAND_MAX * hatching->random_alpha));
				cairo_paint_with_alpha(hatching->draw->cairo_p, alpha);

				draw_x += execute_rate * cos_value;
				draw_y += execute_rate * sin_value;
				execute += execute_rate;
			}
			while(execute < range);

			extend_angle += M_PI;
			//execute_rate = (hatching->size * 0.25) / current_density;
			execute = 0;
			sin_value = sin(extend_angle);
			cos_value = cos(extend_angle);
			draw_x = start_x, draw_y = start_y;
			do
			{
				draw_x += execute_rate * cos_value;
				draw_y += execute_rate * sin_value;

				angle = direction_angle + hatching->start_angle
					+ ((- hatching->random_angle * 0.5) + rand() / (FLOAT_T)RAND_MAX * hatching->random_angle);
				size_random = 1 - rand() / (FLOAT_T)RAND_MAX * hatching->random_size;
				cairo_matrix_init_translate(&matrix, - pattern_width * size_random * 0.5, - pattern_height * size_random * 0.5);
				cairo_matrix_rotate(&matrix, - angle);
				//cairo_matrix_translate(&matrix,  - (hatching->start_x + d * cos(radian) - sin(angle) * pattern_width * size_random),
				//	- (hatching->start_y + d * sin(radian) - cos(angle) * pattern_height * size_random));
				cairo_matrix_translate(&matrix,  - (draw_x - sin(angle) * pattern_width * size_random),
					- draw_y/* - cos(angle) * pattern_height * size_random*/);
				cairo_matrix_scale(&matrix, size_random, size_random);
				cairo_pattern_set_matrix(pattern, &matrix);
				alpha = current_alpha * (1 - (rand() / (FLOAT_T)RAND_MAX * hatching->random_alpha));
				cairo_paint_with_alpha(hatching->draw->cairo_p, alpha);

				execute += execute_rate;
			}
			while(execute < range);

			update = (hatching->size * 0.5) / current_density;
			d += update;
			start_x += step_x * update, start_y += step_y * update;
			current_density += density_rate * update;
			current_alpha += alpha_rate * update;
		} while(d < distance);
	}

	cairo_identity_matrix(hatching->draw->cairo_p);

	cairo_destroy(cairo_info);
	cairo_surface_destroy(surface);

	(void)memcpy(hatching->target->pixels, hatching->before_image, hatching->target->window->pixel_buf_size);

	if((hatching->target->window->flags & DRAW_WINDOW_HAS_SELECTION_AREA) == 0)
	{
		surface = hatching->draw->surface_p;
	}
	else
	{
		surface = hatching->target->window->temp_layer->surface_p;
		(void)memset(hatching->target->window->temp_layer->pixels, 0, hatching->target->window->pixel_buf_size);
		cairo_set_source_surface(hatching->target->window->temp_layer->cairo_p,
			hatching->draw->surface_p, 0, 0);
		cairo_set_operator(hatching->target->window->temp_layer->cairo_p, CAIRO_OPERATOR_OVER);
		cairo_mask_surface(hatching->target->window->temp_layer->cairo_p,
			hatching->target->window->selection->surface_p, 0, 0);
	}

	cairo_set_source_surface(hatching->target->cairo_p, surface, 0, 0);
	cairo_set_operator(hatching->target->cairo_p, CAIRO_OPERATOR_OVER);
	cairo_paint(hatching->target->cairo_p);

	if((hatching->target->flags & LAYER_LOCK_OPACITY) != 0)
	{
		int i;

		for(i=0; i<hatching->target->width * hatching->target->height; i++)
		{
			uint8 alpha = hatching->target->pixels[i*4+3];
			if(hatching->target->pixels[i*4+0] > alpha) hatching->target->pixels[i*4+0] = alpha;
			if(hatching->target->pixels[i*4+1] > alpha) hatching->target->pixels[i*4+1] = alpha;
			if(hatching->target->pixels[i*4+2] > alpha) hatching->target->pixels[i*4+2] = alpha;
		}
	}
}

static void CrossHatchingWidgetAdopt(CROSS_HATCHING_WIDGET* hatching_widget)
{
	CROSS_HATCHING *hatching = hatching_widget->hatching;
	GdkColor color;

	hatching->hatching_type = gtk_combo_box_get_active(GTK_COMBO_BOX(hatching_widget->hatching_type));
	hatching->num_cross = (int)gtk_adjustment_get_value(hatching_widget->num_cross_adjustment);
	hatching->num_lines = (int)gtk_adjustment_get_value(hatching_widget->num_line_adjustment);
	hatching->size = (int)gtk_adjustment_get_value(hatching_widget->size_adjustment);
	gtk_color_button_get_color(GTK_COLOR_BUTTON(hatching_widget->line_color_button), &color);
	hatching->line_color[0] = (uint8)(color.red >> 8);
	hatching->line_color[1] = (uint8)(color.green >> 8);
	hatching->line_color[2] = (uint8)(color.blue >> 8);
	hatching->line_color[3] = (uint8)(gtk_color_button_get_alpha(GTK_COLOR_BUTTON(hatching_widget->line_color_button)) >> 8);
	gtk_color_button_get_color(GTK_COLOR_BUTTON(hatching_widget->back_color_button), &color);
	hatching->back_color[0] = (uint8)(color.red >> 8);
	hatching->back_color[1] = (uint8)(color.green >> 8);
	hatching->back_color[2] = (uint8)(color.blue >> 8);
	hatching->back_color[3] = (uint8)(gtk_color_button_get_alpha(GTK_COLOR_BUTTON(hatching_widget->back_color_button)) >> 8);
	hatching->line_width = gtk_adjustment_get_value(hatching_widget->line_width_adjustment);
	hatching->start_angle = gtk_adjustment_get_value(hatching_widget->start_angle_adjustment) * M_PI / 180;
	hatching->random_size = gtk_adjustment_get_value(hatching_widget->random_size_adjustment);
	hatching->random_angle = gtk_adjustment_get_value(hatching_widget->size_adjustment) * M_PI / 180;
	hatching->ratio = gtk_adjustment_get_value(hatching_widget->ratio_adjustment);
	hatching->shape_ratio = gtk_adjustment_get_value(hatching_widget->shape_ratio_adjustment);
	hatching->start_alpha = gtk_adjustment_get_value(hatching_widget->start_alpha_adjustment) * DIV_PIXEL;
	hatching->end_alpha = gtk_adjustment_get_value(hatching_widget->end_alpha_adjustment) * DIV_PIXEL;
	hatching->random_alpha = gtk_adjustment_get_value(hatching_widget->random_alpha_adjustment) * 0.01;
	hatching->start_density = gtk_adjustment_get_value(hatching_widget->start_density_adjustment) * 0.01;
	hatching->end_density = gtk_adjustment_get_value(hatching_widget->end_density_adjustment) * 0.01;
	hatching->random_density = gtk_adjustment_get_value(hatching_widget->random_density_adjustment) * 0.01;
	hatching->random_seed = (int)gtk_adjustment_get_value(hatching_widget->random_seed_adjustment);

	switch(hatching->hatching_type)
	{
	case CROSS_HATCHING_TYPE_CIRCULAR:
		hatching->detail.circular.circle_ratio
			= gtk_adjustment_get_value(hatching_widget->detail.circular.circle_ratio_adjustment);
		break;
	}

	AdoptCrossHatchingToTargetLayer(hatching);

	gtk_widget_queue_draw(hatching_widget->drawing_area);
	hatching->target->window->flags |= DRAW_WINDOW_UPDATE_ACTIVE_OVER;
	gtk_widget_queue_draw(hatching->target->window->window);
}

static gboolean DisplayCrossHatchingDrawingArea(GtkWidget* widget, GdkEventExpose* event_info, CROSS_HATCHING_WIDGET* hatching_widget)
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

	canvas = hatching_widget->hatching->target->window;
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
					canvas->layer_blend_functions[canvas->work_layer->layer_mode](canvas->work_layer, canvas->temp_layer);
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
			x_rate = (FLOAT_T)widget_size.width / hatching_widget->hatching->target->width;
			y_rate = (FLOAT_T)widget_size.height / hatching_widget->hatching->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - hatching_widget->hatching->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - hatching_widget->hatching->target->width * zoom_rate) * 0.5;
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
		cairo_move_to(cairo_p, x_margin + hatching_widget->hatching->start_x * zoom_rate,
			y_margin + hatching_widget->hatching->start_y * zoom_rate);
		cairo_line_to(cairo_p, x_margin + hatching_widget->hatching->end_x * zoom_rate,
			y_margin + hatching_widget->hatching->end_y * zoom_rate);
		cairo_stroke(cairo_p);
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static gboolean CrossHatchingDrawingAreaButtonPress(GtkWidget* widget, GdkEventButton* event_info, CROSS_HATCHING_WIDGET* hatching_widget)
{
	if(event_info->button == 1)
	{
		CROSS_HATCHING *hatching = hatching_widget->hatching;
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
			x_rate = (FLOAT_T)widget_size.width / hatching_widget->hatching->target->width;
			y_rate = (FLOAT_T)widget_size.height / hatching_widget->hatching->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - hatching_widget->hatching->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - hatching_widget->hatching->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		hatching->start_x = (event_info->x - x_margin) / zoom_rate;
		hatching->start_y = (event_info->y - y_margin) / zoom_rate;
	}

	return TRUE;
}

static gboolean CrossHatchingDrawingAreaMotion(GtkWidget* widget, GdkEventMotion* event_info, CROSS_HATCHING_WIDGET* hatching_widget)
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
		CROSS_HATCHING *hatching = hatching_widget->hatching;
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
			x_rate = (FLOAT_T)widget_size.width / hatching_widget->hatching->target->width;
			y_rate = (FLOAT_T)widget_size.height / hatching_widget->hatching->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - hatching_widget->hatching->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - hatching_widget->hatching->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		hatching->end_x = (x - x_margin) / zoom_rate;
		hatching->end_y = (y - y_margin) / zoom_rate;
	}

	gtk_widget_queue_draw(widget);

	return TRUE;
}

static gboolean CrossHatchingDrawingAreaButtonRelease(GtkWidget* widget, GdkEventButton* event_info, CROSS_HATCHING_WIDGET* hatching_widget)
{
	if(event_info->button == 1)
	{
		CROSS_HATCHING *hatching = hatching_widget->hatching;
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
			x_rate = (FLOAT_T)widget_size.width / hatching_widget->hatching->target->width;
			y_rate = (FLOAT_T)widget_size.height / hatching_widget->hatching->target->height;

			if(x_rate < y_rate)
			{
				zoom_rate = x_rate;
				x_margin = 0;
				y_margin = (widget_size.height - hatching_widget->hatching->target->height * zoom_rate) * 0.5;
			}
			else
			{
				zoom_rate = y_rate;
				x_margin = (widget_size.width - hatching_widget->hatching->target->width * zoom_rate) * 0.5;
				y_margin = 0;
			}
			zoom_rate = (x_rate < y_rate) ? x_rate : y_rate;
		}

		hatching->end_x = (event_info->x - x_margin) / zoom_rate;
		hatching->end_y = (event_info->y - y_margin) / zoom_rate;

		CrossHatchingWidgetAdopt(hatching_widget);

		gtk_widget_queue_draw(hatching_widget->drawing_area);
	}

	return TRUE;
}

static void CrossHatchingDrawingAreaChangeSize(GtkWidget* drawing_area, GtkAllocation* allocation, CROSS_HATCHING_WIDGET* hatching_widget)
{
	gtk_widget_queue_draw(drawing_area);
}

static void AddCrossHatchingHistory(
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
	CROSS_HATCHING hatching;
	CROSS_HATCHING_WIDGET widget = {0};
	DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
	char str[1024];
	gint result;

	if(canvas == NULL)
	{
		return 0;
	}

	setlocale(LC_ALL, "");
	bindtextdomain("cross_hatching", "./lang");
	(void)sprintf(str, "cross_hatching_%s", setlocale(LC_COLLATE, NULL));
	textdomain("cross_hatching_JP");

	InitializeCrossHatching(&hatching, canvas->active_layer);
	widget.hatching = &hatching;
	MakeCrossHatchingWidget(&widget);

	gtk_widget_show_all(widget.dialog);
	result = gtk_dialog_run(GTK_DIALOG(widget.dialog));
	if(result == GTK_RESPONSE_OK)
	{
		AddCrossHatchingHistory(canvas, hatching.target, hatching.before_image,
			hatching.target->pixels, plug_in_name);
	}
	else
	{
		(void)memcpy(hatching.target->pixels, hatching.before_image, canvas->pixel_buf_size);
		canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_OVER;
		gtk_widget_queue_draw(canvas->window);
	}

	ReleaseCrossHatching(&hatching);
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
