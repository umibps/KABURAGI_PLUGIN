#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <string.h>
#include "stable_diffusion.h"
#include "stable_diffusion_widget.h"
#include "extention_widget.h"
#include "common_widget.h"
#include "../../ini_file.h"
#include "../../application.h"

#ifdef _MSC_VER
# include <direct.h>
# define getcwd _getcwd
# define chdir _chdir
#endif

static void CheckButtonStateChanged(GtkWidget* button, int* store)
{
	*store = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button));
}

static void FileSelectButtonChanged(GtkWidget* button, char** path)
{
	// g_free(*path);
	*path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(button));
}

void InitializeExtentionLabelString(
	STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data,
	const char* file_path
)
{
	INI_FILE *ini_file;
	FILE *fp = NULL;

	if(file_path != NULL)
	{
		fp = fopen(file_path, "rb");
	}

	if(fp != NULL)
	{
		size_t file_size;
		(void)fseek(fp, SEEK_END, 0);
		file_size = ftell(fp);
		rewind(fp);

		widget_data->label_string.own_memory = TRUE;
		ini_file = CreateIniFile(fp,
				(size_t (*)(void*, size_t, size_t, void*))fread, file_size, INI_READ);
	}
	else
	{
		widget_data->label_string.own_memory = FALSE;
		widget_data->label_string.enabled = "Enabled";
		widget_data->label_string.there_is_no_any_setting = "Thre is no any setting.";
		widget_data->label_string.control_net.control_net_mode = "Mode";
		widget_data->label_string.control_net.control_net_names[STABLE_DIFFUSION_CONTROL_NET_CANNY] = "Canny";
		widget_data->label_string.control_net.control_net_names[STABLE_DIFFUSION_CONTROL_NET_OPENPOSE] = "Openpose";
		widget_data->label_string.control_net.lower_threshold = "Lower threshold";
		widget_data->label_string.control_net.higher_threshold = "Higher threshold";
	}
}

static void ReleaseExtentionLabelMemory(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	if(widget_data->label_string.own_memory)
	{
		MemoryFree(widget_data->label_string.enabled);
		MemoryFree(widget_data->label_string.there_is_no_any_setting);
		MemoryFree(widget_data->label_string.control_net.control_net_mode);
		MemoryFree(widget_data->label_string.control_net.lower_threshold);
		MemoryFree(widget_data->label_string.control_net.higher_threshold);
	}
}

static void InitializeExtentionWidget(
	STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data,
	const char* lang_file_path,
	void* main_data,
	void* main_widget
)
{
	widget_data->initialized = TRUE;

	InitializeExtentionLabelString(widget_data, lang_file_path);
	widget_data->main_data = main_data;
	widget_data->main_widget = main_widget;
	widget_data->setting_data = &((STABLE_DIFFUSION_PLUGIN_DATA*)main_data)->extention;
}

static void AdjustmentIntegerValueChanged(GtkAdjustment* adjustment, int* value)
{
	*value = (int)gtk_adjustment_get_value(adjustment);
}

static void AdjustmentFloatValueChanged(GtkAdjustment* adjustment, FLOAT_T* value)
{
	*value = gtk_adjustment_get_value(adjustment);
}

static void LowerThresholIntegerValueChanged(GtkAdjustment* adjustment, int* value)
{
	GtkAdjustment *higher_adjustment;

	higher_adjustment = GTK_ADJUSTMENT(g_object_get_data(G_OBJECT(adjustment), "higher_adjustment"));

	*value = (int)gtk_adjustment_get_value(adjustment);
	gtk_adjustment_set_lower(higher_adjustment, *value);
}

static void ToggleButtonStateChanged(GtkWidget* button, int* store_state)
{
	*store_state = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button));
}

static void FileChooserSelectionChanged(GtkWidget* chooser, const char** path)
{
	const char *local_path;
	free((void*)*path);
	local_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
	*path = strdup(local_path);
	g_free((void*)local_path);
}

static GtkWidget* MakeModelFileChooserButton(const char** path, const char* title)
{
	GtkWidget *button;
	GtkFileFilter *filter;

	button = gtk_file_chooser_button_new(title, GTK_FILE_CHOOSER_ACTION_OPEN);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(button), filter);

	gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(button), *path);

	(void)g_signal_connect(G_OBJECT(button), "selection-changed",
				G_CALLBACK(FileChooserSelectionChanged), (void*)path);

	return button;
}

static void HigherThresholIntegerValueChanged(GtkAdjustment* adjustment, int* value)
{
	GtkAdjustment *lower_adjustment;

	lower_adjustment = GTK_ADJUSTMENT(g_object_get_data(G_OBJECT(adjustment), "lower_adjustment"));

	*value = (int)gtk_adjustment_get_value(adjustment);
	gtk_adjustment_set_upper(lower_adjustment, *value);
}

void MakeCannySettingWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data, GtkWidget* vbox)
{
	GtkWidget *expander;
	GtkWidget *expander_box;
	GtkWidget *hbox;
	GtkWidget *control;
	GtkAdjustment *adjustment;
	GtkAdjustment *lower_adjustment, *higher_adjustment;
	char str[256];

	expander = gtk_expander_new("Canny");
	expander_box = gtk_vbox_new(FALSE, 0);
	gtk_container_add(GTK_CONTAINER(expander), expander_box);

	control = gtk_check_button_new_with_label("Enabled");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control),
			widget_data->setting_data->control_net_setting.canny_setting.enabled);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
			G_CALLBACK(ToggleButtonStateChanged), &widget_data->setting_data->control_net_setting.canny_setting.enabled);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	control = MakeModelFileChooserButton(&widget_data->setting_data->control_net_setting.canny_setting.model_file_path,
								"Canny Model");
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);
	
	hbox = gtk_hbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(expander_box), hbox, FALSE, FALSE, 0);
	(void)sprintf(str, "%s : ", widget_data->label_string.control_net.lower_threshold);
	lower_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->control_net_setting.canny_setting.lower_threshold,
		0, 10000, 1, 0, 0));
	(void)g_signal_connect(G_OBJECT(lower_adjustment), "value_changed",
			G_CALLBACK(LowerThresholIntegerValueChanged), &widget_data->setting_data->control_net_setting.canny_setting.lower_threshold);
	control = SpinScaleNew(lower_adjustment, str, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);

	(void)sprintf(str, "%s : ", widget_data->label_string.control_net.lower_threshold);
	higher_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->control_net_setting.canny_setting.higher_threshold,
		0, 10000, 1, 0, 0));
	g_object_set_data(G_OBJECT(lower_adjustment), "higher_adjustment", higher_adjustment);
	g_object_set_data(G_OBJECT(higher_adjustment), "lower_adjustment", lower_adjustment);
	(void)g_signal_connect(G_OBJECT(higher_adjustment), "value_changed",
			G_CALLBACK(HigherThresholIntegerValueChanged), &widget_data->setting_data->control_net_setting.canny_setting.higher_threshold);
	control = SpinScaleNew(higher_adjustment, str, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);


	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->control_net_setting.canny_setting.conditioning_scale,
							0, 10, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "Conditioning Scale", 1);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed", G_CALLBACK(AdjustmentFloatValueChanged),
					&widget_data->setting_data->control_net_setting.canny_setting.conditioning_scale);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	gtk_box_pack_start(GTK_BOX(vbox), expander, FALSE, FALSE, 0);
}

void MakeOpenPoseSettingWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data, GtkWidget* vbox)
{
	GtkWidget *expander;
	GtkWidget *expander_box;
	GtkWidget *control;
	GtkAdjustment *adjustment;
	
	expander = gtk_expander_new("Open Pose");
	expander_box = gtk_vbox_new(FALSE, 0);
	gtk_container_add(GTK_CONTAINER(expander), expander_box);

	control = gtk_check_button_new_with_label("Enabled");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control),
			widget_data->setting_data->control_net_setting.openpose_setting.enabled);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
			G_CALLBACK(ToggleButtonStateChanged), &widget_data->setting_data->control_net_setting.openpose_setting.enabled);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);


	control = MakeModelFileChooserButton(&widget_data->setting_data->control_net_setting.openpose_setting.model_file_path,
					"Open Pose Model");
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->control_net_setting.openpose_setting.conditioning_scale,
							0, 10, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "Conditioning Scale", 1);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed", G_CALLBACK(AdjustmentFloatValueChanged),
					&widget_data->setting_data->control_net_setting.openpose_setting.conditioning_scale);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	gtk_box_pack_start(GTK_BOX(vbox), expander, FALSE, FALSE, 0);
}

void MakeAnyTestSettingWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data, GtkWidget* vbox)
{
	GtkWidget *expander;
	GtkWidget *expander_box;
	GtkWidget *control;
	GtkAdjustment *adjustment;
	
	expander = gtk_expander_new("Any Test");
	expander_box = gtk_vbox_new(FALSE, 0);
	gtk_container_add(GTK_CONTAINER(expander), expander_box);

	control = gtk_check_button_new_with_label("Enabled");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control),
			widget_data->setting_data->control_net_setting.any_test_setting.enabled);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
			G_CALLBACK(ToggleButtonStateChanged), &widget_data->setting_data->control_net_setting.any_test_setting.enabled);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);


	control = MakeModelFileChooserButton(&widget_data->setting_data->control_net_setting.any_test_setting.model_file_path,
					"Any Test Model");
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->control_net_setting.any_test_setting.conditioning_scale,
							0, 10, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "Conditioning Scale", 1);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed", G_CALLBACK(AdjustmentFloatValueChanged),
					&widget_data->setting_data->control_net_setting.any_test_setting.conditioning_scale);
	gtk_box_pack_start(GTK_BOX(expander_box), control, FALSE, FALSE, 0);

	gtk_box_pack_start(GTK_BOX(vbox), expander, FALSE, FALSE, 0);
}

GtkWidget* MakeControlNetSettingBoxWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkWidget *box;

	box = gtk_vbox_new(FALSE, 0);
	widget_data->control_net_setting_box = box;

	MakeCannySettingWidget(widget_data, box);
	MakeOpenPoseSettingWidget(widget_data, box);
	MakeAnyTestSettingWidget(widget_data, box);

	return box;
}

static void UpdateControlNetInputImage(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	switch(widget_data->control_net_input_type)
	{
	case STABLE_DIFFUSION_INPUT_TYPE_CANVAS:
		free(widget_data->setting_data->control_net_setting.input_pixel_data);
		if(canvas == NULL)
		{
			widget_data->setting_data->control_net_setting.input_pixel_data = NULL;
			widget_data->setting_data->control_net_setting.image_width = 0;
			widget_data->setting_data->control_net_setting.image_height = 0;
		}
		else
		{
			widget_data->setting_data->control_net_setting.input_pixel_data =
				(unsigned char*)malloc(canvas->stride * canvas->height);
			(void)memcpy(widget_data->setting_data->control_net_setting.input_pixel_data,
				canvas->mixed_layer->pixels, canvas->stride * canvas->height);
			widget_data->setting_data->control_net_setting.image_width = canvas->width;
			widget_data->setting_data->control_net_setting.image_height = canvas->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_LAYER:
		free(widget_data->setting_data->control_net_setting.input_pixel_data);
		if(widget_data->setting_data->control_net_setting.source_layer == NULL)
		{
			widget_data->setting_data->control_net_setting.input_pixel_data = NULL;
			widget_data->setting_data->control_net_setting.image_width = 0;
			widget_data->setting_data->control_net_setting.image_height = 0;
		}
		else
		{
			LAYER *layer = (LAYER*)widget_data->setting_data->control_net_setting.source_layer;
			widget_data->setting_data->control_net_setting.input_pixel_data =
				(unsigned char*)malloc(layer->stride * layer->height);
			(void)memcpy(widget_data->setting_data->control_net_setting.input_pixel_data,
				layer->pixels, layer->stride * layer->height);
			widget_data->setting_data->control_net_setting.image_width = layer->width;
			widget_data->setting_data->control_net_setting.image_height = layer->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_FILE:
		free(widget_data->setting_data->control_net_setting.input_pixel_data);
		widget_data->setting_data->control_net_setting.input_pixel_data = NULL;
		{
			char *path = gtk_file_chooser_get_filename_utf8(
				GTK_FILE_CHOOSER(widget_data->control_net_source_image_chooser));
			GdkPixbuf *pixbuf, *old_buf;
			int width, height, stride;
			uint8 *file_pixels;

			pixbuf = gdk_pixbuf_new_from_file_utf8(path, NULL);
			if(pixbuf != NULL)
			{
				if(gdk_pixbuf_get_has_alpha(pixbuf) == FALSE)
				{
					old_buf = pixbuf;
					pixbuf = gdk_pixbuf_add_alpha(pixbuf, FALSE, 0x0, 0x0, 0x0);
					g_object_unref(old_buf);
				}
				width = gdk_pixbuf_get_width(pixbuf);
				height = gdk_pixbuf_get_height(pixbuf);
				stride = gdk_pixbuf_get_rowstride(pixbuf);
				widget_data->setting_data->control_net_setting.input_pixel_data =
					(uint8*)malloc(height * stride);
				file_pixels = gdk_pixbuf_get_pixels(pixbuf);
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
				{
					int i;
					for(i=0; i<width * height; i++)
					{
						uint8 swap = widget_data->setting_data->control_net_setting.input_pixel_data[i*4];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4]
							= widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2] = swap;
					}
				}
#endif
				(void)memcpy(widget_data->setting_data->control_net_setting.input_pixel_data,
						file_pixels, height * stride);
				widget_data->setting_data->control_net_setting.image_width = width;
				widget_data->setting_data->control_net_setting.image_height = height;
				g_object_unref(pixbuf);
			}
			g_free(path);
		}
		break;
	}

	gtk_widget_queue_draw(widget_data->control_net_source_image_viewer);
}

static void UpdateReferenceImage(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	switch(widget_data->reference_input_type)
	{
	case STABLE_DIFFUSION_INPUT_TYPE_CANVAS:
		free(widget_data->setting_data->control_net_setting.reference_pixel_data);
		if(canvas == NULL)
		{
			widget_data->setting_data->control_net_setting.reference_pixel_data = NULL;
			widget_data->setting_data->control_net_setting.reference_width = 0;
			widget_data->setting_data->control_net_setting.reference_height = 0;
		}
		else
		{
			widget_data->setting_data->control_net_setting.reference_pixel_data =
				(unsigned char*)malloc(canvas->stride * canvas->height);
			(void)memcpy(widget_data->setting_data->control_net_setting.reference_pixel_data,
				canvas->mixed_layer->pixels, canvas->stride * canvas->height);
			widget_data->setting_data->control_net_setting.reference_width = canvas->width;
			widget_data->setting_data->control_net_setting.reference_height = canvas->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_LAYER:
		free(widget_data->setting_data->control_net_setting.reference_pixel_data);
		if(widget_data->setting_data->control_net_setting.source_layer == NULL)
		{
			widget_data->setting_data->control_net_setting.reference_pixel_data = NULL;
			widget_data->setting_data->control_net_setting.reference_width = 0;
			widget_data->setting_data->control_net_setting.reference_height = 0;
		}
		else
		{
			LAYER *layer = (LAYER*)widget_data->setting_data->control_net_setting.source_layer;
			widget_data->setting_data->control_net_setting.reference_pixel_data =
				(unsigned char*)malloc(layer->stride * layer->height);
			(void)memcpy(widget_data->setting_data->control_net_setting.reference_pixel_data,
				layer->pixels, layer->stride * layer->height);
			widget_data->setting_data->control_net_setting.reference_width = layer->width;
			widget_data->setting_data->control_net_setting.reference_height = layer->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_FILE:
		free(widget_data->setting_data->control_net_setting.input_pixel_data);
		widget_data->setting_data->control_net_setting.input_pixel_data = NULL;
		{
			char *path = gtk_file_chooser_get_filename_utf8(
				GTK_FILE_CHOOSER(widget_data->reference_image_chooser));
			GdkPixbuf *pixbuf, *old_buf;
			int width, height, stride;
			uint8 *file_pixels;

			pixbuf = gdk_pixbuf_new_from_file_utf8(path, NULL);
			if(pixbuf != NULL)
			{
				if(gdk_pixbuf_get_has_alpha(pixbuf) == FALSE)
				{
					old_buf = pixbuf;
					pixbuf = gdk_pixbuf_add_alpha(pixbuf, FALSE, 0x0, 0x0, 0x0);
					g_object_unref(old_buf);
				}
				width = gdk_pixbuf_get_width(pixbuf);
				height = gdk_pixbuf_get_height(pixbuf);
				stride = gdk_pixbuf_get_rowstride(pixbuf);
				widget_data->setting_data->control_net_setting.reference_pixel_data =
					(uint8*)malloc(height * stride);
				file_pixels = gdk_pixbuf_get_pixels(pixbuf);
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
				{
					int i;
					for(i=0; i<width * height; i++)
					{
						uint8 swap = widget_data->setting_data->control_net_setting.input_pixel_data[i*4];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4]
							= widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2] = swap;
					}
				}
#endif
				(void)memcpy(widget_data->setting_data->control_net_setting.reference_pixel_data,
						file_pixels, height * stride);
				widget_data->setting_data->control_net_setting.reference_width = width;
				widget_data->setting_data->control_net_setting.reference_height = height;
				g_object_unref(pixbuf);
			}
			g_free(path);
		}
		break;
	}

	gtk_widget_queue_draw(widget_data->reference_image_viewer);
}

static void ControlNetInputLayerChanged(GtkWidget* combo, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data)->app);

	if(canvas != NULL)
	{
		char *text;

#if GTK_MAJOR_VERSION <= 2
		text = gtk_combo_box_get_active_text(GTK_COMBO_BOX(combo));
#else
		text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
#endif

		widget_data->setting_data->control_net_setting.source_layer =
			SearchLayer(canvas->layer, text);

		UpdateControlNetInputImage(widget_data);

		g_free(text);
	}
}

static void ControlNetInputImageChanged(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	if(GTK_IS_TOGGLE_BUTTON(button))
	{
		if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
		{
			widget_data->control_net_input_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "button_id"));
		}
	}
	gtk_widget_set_sensitive(widget_data->control_net_source_image_chooser,
				widget_data->control_net_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE);
	UpdateControlNetInputImage(widget_data);
}

static void ReferenceImageChanged(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	if(GTK_IS_TOGGLE_BUTTON(button))
	{
		if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
		{
			widget_data->reference_input_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "button_id"));
		}
	}
	gtk_widget_set_sensitive(widget_data->reference_image_chooser,
			widget_data->reference_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE);
	UpdateReferenceImage(widget_data);
}

static void ControlNetInputFileChanged(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	UpdateControlNetInputImage(widget_data);
}

static gboolean DisplayControlNetInputImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	cairo_matrix_t matrix;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(widget_data->setting_data->control_net_setting.input_pixel_data != NULL)
	{
		double scale_width,	scale_height;
		scale_width = (double)widget_data->setting_data->control_net_setting.image_width / allocate.width;
		scale_height = (double)widget_data->setting_data->control_net_setting.image_height / allocate.height;
		image_scale = (scale_width < scale_height) ? scale_width : scale_height;

#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0; i<widget_data->setting_data->control_net_setting.image_width * widget_data->setting_data->control_net_setting.image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->control_net_setting.input_pixel_data[i*4];
				widget_data->setting_data->control_net_setting.input_pixel_data[i*4]
					= widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2];
				widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2] = swap;
			}
		}
#endif
		cairo_matrix_init_scale(&matrix, 1 / image_scale, 1 / image_scale);
		surface = cairo_image_surface_create_for_data(widget_data->setting_data->control_net_setting.input_pixel_data,
			CAIRO_FORMAT_ARGB32, widget_data->setting_data->control_net_setting.image_width,
				widget_data->setting_data->control_net_setting.image_height, 4 * widget_data->setting_data->control_net_setting.image_width);
		pattern = cairo_pattern_create_for_surface(surface);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_pattern_destroy(pattern);
		cairo_surface_destroy(surface);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0; i<widget_data->setting_data->control_net_setting.image_width * widget_data->setting_data->control_net_setting.image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->control_net_setting.input_pixel_data[i*4];
				widget_data->setting_data->control_net_setting.input_pixel_data[i*4]
					= widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2];
				widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2] = swap;
			}
		}
#endif
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

static gboolean DisplayReferenceImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	cairo_matrix_t matrix;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(widget_data->setting_data->control_net_setting.reference_pixel_data != NULL)
	{
		double scale_width,	scale_height;
		scale_width = (double)widget_data->setting_data->control_net_setting.reference_width / allocate.width;
		scale_height = (double)widget_data->setting_data->control_net_setting.reference_height / allocate.height;
		image_scale = (scale_width < scale_height) ? scale_width : scale_height;

#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0;
				i<widget_data->setting_data->control_net_setting.reference_width * widget_data->setting_data->control_net_setting.reference_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->control_net_setting.reference_pixel_data[i*4];
				widget_data->setting_data->control_net_setting.reference_pixel_data[i*4]
					= widget_data->setting_data->control_net_setting.reference_pixel_data[i*4+2];
				widget_data->setting_data->control_net_setting.reference_pixel_data[i*4+2] = swap;
			}
		}
#endif
		cairo_matrix_init_scale(&matrix, image_scale, image_scale);
		surface = cairo_image_surface_create_for_data(widget_data->setting_data->control_net_setting.reference_pixel_data,
			CAIRO_FORMAT_ARGB32, widget_data->setting_data->control_net_setting.reference_width,
				widget_data->setting_data->control_net_setting.reference_height, 4 * widget_data->setting_data->control_net_setting.reference_width);
		pattern = cairo_pattern_create_for_surface(surface);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_pattern_destroy(pattern);
		cairo_surface_destroy(surface);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0;
				i<widget_data->setting_data->control_net_setting.reference_width * widget_data->setting_data->control_net_setting.reference_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->control_net_setting.reference_pixel_data[i*4];
				widget_data->setting_data->control_net_setting.reference_pixel_data[i*4]
					= widget_data->setting_data->control_net_setting.reference_pixel_data[i*4+2];
				widget_data->setting_data->control_net_setting.reference_pixel_data[i*4+2] = swap;
			}
		}
#endif
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

GtkWidget* MakeControlNetWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	GtkWidget *tab, *whole_box;
	GtkWidget *main_box, *setting, *setting_box, *vbox, *hbox;
	GtkWidget *combo;
	GtkWidget *button;
	GtkWidget *radio_buttons[4];

	whole_box = gtk_vbox_new(FALSE, 0);
	tab = gtk_notebook_new();

	gtk_box_pack_start(GTK_BOX(whole_box), tab, TRUE, TRUE, 0);

	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);
	main_box = gtk_hbox_new(FALSE, 0);
	(void)g_signal_connect_swapped(G_OBJECT(main_box), "destroy", G_CALLBACK(ReleaseExtentionLabelMemory), widget_data);
	(void)gtk_notebook_append_page(GTK_NOTEBOOK(tab), main_box, gtk_label_new("Setting"));

	vbox = gtk_vbox_new(FALSE, 0);

	setting = MakeControlNetSettingBoxWidget(widget_data);
	widget_data->control_net_setting = setting;
	setting_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(setting_box), setting, FALSE, FALSE, 0);
	widget_data->control_net_setting_box = setting_box;
	gtk_box_pack_start(GTK_BOX(vbox), setting_box, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), vbox, FALSE, FALSE, 0);

	vbox = gtk_vbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS] = gtk_radio_button_new_with_label(NULL, "Input Image from Canvas");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_CANVAS));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "toggled",
		G_CALLBACK(ControlNetInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(vbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from Layer");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_LAYER));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "toggled",
		G_CALLBACK(ControlNetInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	combo = gtk_combo_box_new_text();
#else
	combo = gtk_combo_box_text_new();
#endif
	widget_data->control_net_layer_selector = combo;
	InitializeLayerSelector(combo, canvas);
	gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from File");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_FILE));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "toggled",
		G_CALLBACK(ControlNetInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE], FALSE, FALSE, 0);
	widget_data->control_net_source_image_chooser = gtk_file_chooser_button_new("Select Image File", GTK_FILE_CHOOSER_ACTION_OPEN);
	(void)g_signal_connect(G_OBJECT(widget_data->control_net_source_image_chooser), "selection-changed",
		G_CALLBACK(ControlNetInputFileChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), widget_data->control_net_source_image_chooser, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

	if(canvas == NULL)
	{
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE);
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE);
		gtk_widget_set_sensitive(combo, FALSE);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), TRUE);
		widget_data->control_net_input_type = STABLE_DIFFUSION_INPUT_TYPE_FILE;
	}

	widget_data->control_net_source_image_viewer = gtk_drawing_area_new();
	gtk_widget_set_events(widget_data->control_net_source_image_viewer, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(widget_data->control_net_source_image_viewer, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(widget_data->control_net_source_image_viewer), "expose_event",
			G_CALLBACK(DisplayControlNetInputImage), widget_data);
#else
	(void)g_signal_connect(G_OBJECT(widget_data->control_net_source_image_viewer), "draw",
			G_CALLBACK(DisplayControlNetInputImage), widget_data);
#endif
	gtk_box_pack_start(GTK_BOX(vbox), widget_data->control_net_source_image_viewer, TRUE, TRUE, 0);

	gtk_box_pack_start(GTK_BOX(main_box), vbox, FALSE, FALSE, 0);


	main_box = gtk_hbox_new(FALSE, 0);
	(void)gtk_notebook_append_page(GTK_NOTEBOOK(tab), main_box, gtk_label_new("Reference"));

	button = gtk_check_button_new_with_label("Enable");
	(void)g_signal_connect(G_OBJECT(button), "toggled", G_CALLBACK(CheckButtonStateChanged),
			&widget_data->setting_data->control_net_setting.reference_only_enable);
	vbox = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), button, FALSE, FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS] = gtk_radio_button_new_with_label(NULL, "Input Image from Canvas");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_CANVAS));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "toggled",
		G_CALLBACK(ReferenceImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(vbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from Layer");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_LAYER));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "toggled",
		G_CALLBACK(ReferenceImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	combo = gtk_combo_box_new_text();
#else
	combo = gtk_combo_box_text_new();
#endif
	widget_data->control_net_layer_selector = combo;
	InitializeLayerSelector(combo, canvas);
	gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from File");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_FILE));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "toggled",
		G_CALLBACK(ReferenceImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE], FALSE, FALSE, 0);
	widget_data->reference_image_chooser = gtk_file_chooser_button_new("Select Image File", GTK_FILE_CHOOSER_ACTION_OPEN);
	(void)g_signal_connect(G_OBJECT(widget_data->reference_image_chooser), "selection-changed",
		G_CALLBACK(ReferenceImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), widget_data->reference_image_chooser, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), vbox, FALSE, FALSE, 0);

	if(canvas == NULL)
	{
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE);
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE);
		gtk_widget_set_sensitive(combo, FALSE);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), TRUE);
		widget_data->reference_input_type = STABLE_DIFFUSION_INPUT_TYPE_FILE;
	}

	widget_data->reference_image_viewer = gtk_drawing_area_new();
	gtk_widget_set_events(widget_data->reference_image_viewer, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(widget_data->reference_image_viewer, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(widget_data->reference_image_viewer), "expose_event",
			G_CALLBACK(DisplayReferenceImage), widget_data);
#else
	(void)g_signal_connect(G_OBJECT(widget_data->reference_image_viewer), "draw",
			G_CALLBACK(DisplayReferenceImage), widget_data);
#endif
	gtk_box_pack_start(GTK_BOX(main_box), widget_data->reference_image_viewer, FALSE, FALSE, 2);

	return whole_box;
}

GtkWidget* MakeEasyNegativeVaeWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkWidget *main_box, *hbox, *vbox;
	GtkWidget *label;
	GtkWidget *button;
	GtkWidget *frame;
	GtkFileChooser *file_chooser;
	GtkFileFilter *filter;
	char str[256];

	main_box = gtk_vbox_new(FALSE, 0);

	frame = gtk_frame_new("EasyNegative");
	vbox = gtk_vbox_new(FALSE, 0);
	button = gtk_check_button_new_with_label(widget_data->label_string.enabled);
	(void)g_signal_connect(G_OBJECT(button), "toggled", G_CALLBACK(CheckButtonStateChanged),
			&widget_data->setting_data->easy_negative_setting.enabled);
	gtk_box_pack_start(GTK_BOX(vbox), button, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	(void)sprintf(str, "%s : ", "Model File");
	label = gtk_label_new(str);
	button = gtk_file_chooser_button_new("Select Model (.ckpt, .safetensors) File", GTK_FILE_CHOOSER_ACTION_OPEN);
	file_chooser = GTK_FILE_CHOOSER(button);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_chooser_add_filter(file_chooser, filter);
	(void)g_signal_connect(G_OBJECT(button), "selection-changed",
		G_CALLBACK(FileSelectButtonChanged), &widget_data->setting_data->easy_negative_setting.model_file_path);
	if(widget_data->setting_data->easy_negative_setting.model_file_path != NULL && *widget_data->setting_data->easy_negative_setting.model_file_path != '\0')
	{
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(button), widget_data->setting_data->easy_negative_setting.model_file_path);
	}
	else
	{
		char path[4096];
		(void)sprintf(path, "%s/stable_diffusion/EasyNegativeModels", ((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app->current_path);
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(button), path);
	}
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), button, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_container_add(GTK_CONTAINER(frame), vbox);
	gtk_box_pack_start(GTK_BOX(main_box), frame, FALSE, FALSE, 0);

	frame = gtk_frame_new("VAE");
	vbox = gtk_vbox_new(FALSE, 0);
	button = gtk_check_button_new_with_label(widget_data->label_string.enabled);
	(void)g_signal_connect(G_OBJECT(button), "toggled", G_CALLBACK(CheckButtonStateChanged),
			&widget_data->setting_data->vae_setting.enabled);
	gtk_box_pack_start(GTK_BOX(vbox), button, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	(void)sprintf(str, "%s : ", "Model File");
	label = gtk_label_new(str);
	button = gtk_file_chooser_button_new("Select Model (.ckpt, .safetensors) File", GTK_FILE_CHOOSER_ACTION_OPEN);
	file_chooser = GTK_FILE_CHOOSER(button);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[cC][kK][pP][tT]");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_chooser_add_filter(file_chooser, filter);
	(void)g_signal_connect(G_OBJECT(button), "selection-changed",
		G_CALLBACK(FileSelectButtonChanged), &widget_data->setting_data->vae_setting.model_file_path);
	if(widget_data->setting_data->vae_setting.model_file_path != NULL && *widget_data->setting_data->vae_setting.model_file_path != '\0')
	{
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(button), widget_data->setting_data->vae_setting.model_file_path);
	}
	else
	{
		char path[4096];
		(void)sprintf(path, "%s/stable_diffusion/ckpt", ((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app->current_path);
		gtk_file_chooser_select_uri(GTK_FILE_CHOOSER(button), path);
	}
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), button, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_container_add(GTK_CONTAINER(frame), vbox);
	gtk_box_pack_start(GTK_BOX(main_box), frame, FALSE, FALSE, 0);

	return main_box;
}

GtkWidget* MakeLoraWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkWidget *main_box;
	GtkWidget *label;
	GtkWidget *hbox;
	GtkWidget *control;
	GtkFileChooser *file_chooser;
	GtkFileFilter *filter;
	char str[256];

	main_box = gtk_vbox_new(FALSE, 0);
	control = gtk_check_button_new_with_label(widget_data->label_string.enabled);
	(void)g_signal_connect(G_OBJECT(control), "toggled", G_CALLBACK(CheckButtonStateChanged),
			&widget_data->setting_data->lora_setting.enabled);
	gtk_box_pack_start(GTK_BOX(main_box), control, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	(void)sprintf(str, "%s : ", "Model File");
	label = gtk_label_new(str);
	control = gtk_file_chooser_button_new("Select Model (.safetensors) File", GTK_FILE_CHOOSER_ACTION_OPEN);
	file_chooser = GTK_FILE_CHOOSER(control);
	filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, "Model File");
	gtk_file_filter_add_pattern(filter, "*.[sS][aA][fF][eE][tT][eE][nN][sS][oO][rR][sS]");
	gtk_file_chooser_add_filter(file_chooser, filter);
	(void)g_signal_connect(G_OBJECT(control), "selection-changed",
		G_CALLBACK(FileSelectButtonChanged), &widget_data->setting_data->lora_setting.model_file_path);
	if(widget_data->setting_data->lora_setting.model_file_path != NULL && *widget_data->setting_data->lora_setting.model_file_path != '\0')
	{
		gtk_file_chooser_select_uri(file_chooser, widget_data->setting_data->lora_setting.model_file_path);
	}
	else
	{
		char path[4096];
		(void)sprintf(path, "%s/stable_diffusion/ckpt", ((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app->current_path);
		gtk_file_chooser_select_uri(file_chooser, path);
	}
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(hbox), control, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), hbox, FALSE, FALSE, 0);

	return main_box;
}

static void TaggerTypeChanged(GtkWidget* selector, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	widget_data->setting_data->tagger_setting.type = (eTAGGER_TYPE)gtk_combo_box_get_active(GTK_COMBO_BOX(selector));
}

static void TaggerThresholdChanged(GtkAdjustment* adjustment, TAGGER_SETTING* setting)
{
	setting->threshold = gtk_adjustment_get_value(adjustment) * 0.01;
}

static void UpdateTaggerInputImage(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	switch(widget_data->tagger_input_type)
	{
	case STABLE_DIFFUSION_INPUT_TYPE_CANVAS:
		free(widget_data->setting_data->tagger_setting.image_pixels);
		if(canvas == NULL)
		{
			widget_data->setting_data->tagger_setting.image_pixels = NULL;
			widget_data->setting_data->tagger_setting.image_width = 0;
			widget_data->setting_data->tagger_setting.image_height = 0;
		}
		else
		{
			widget_data->setting_data->tagger_setting.image_pixels =
				(unsigned char*)malloc(canvas->stride * canvas->height);
			(void)memcpy(widget_data->setting_data->tagger_setting.image_pixels,
				canvas->mixed_layer->pixels, canvas->stride * canvas->height);
			widget_data->setting_data->tagger_setting.image_width = canvas->width;
			widget_data->setting_data->tagger_setting.image_height = canvas->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_LAYER:
		free(widget_data->setting_data->tagger_setting.image_pixels);
		if(widget_data->setting_data->tagger_setting.source_layer == NULL)
		{
			widget_data->setting_data->tagger_setting.image_pixels = NULL;
			widget_data->setting_data->tagger_setting.image_width = 0;
			widget_data->setting_data->tagger_setting.image_height = 0;
		}
		else
		{
			LAYER *layer = (LAYER*)widget_data->setting_data->tagger_setting.source_layer;
			widget_data->setting_data->tagger_setting.image_pixels =
				(unsigned char*)malloc(layer->stride * layer->height);
			(void)memcpy(widget_data->setting_data->tagger_setting.image_pixels,
				layer->pixels, layer->stride * layer->height);
			widget_data->setting_data->tagger_setting.image_width = layer->width;
			widget_data->setting_data->tagger_setting.image_height = layer->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_FILE:
		free(widget_data->setting_data->tagger_setting.image_pixels);
		widget_data->setting_data->tagger_setting.image_pixels = NULL;
		{
			char *path = gtk_file_chooser_get_filename_utf8(
				GTK_FILE_CHOOSER(widget_data->tagger_image_file_button));
			GdkPixbuf *pixbuf, *old_buf;
			int width, height, stride;
			uint8 *file_pixels;

			pixbuf = gdk_pixbuf_new_from_file_utf8(path, NULL);
			if(pixbuf != NULL)
			{
				if(gdk_pixbuf_get_has_alpha(pixbuf) == FALSE)
				{
					old_buf = pixbuf;
					pixbuf = gdk_pixbuf_add_alpha(pixbuf, FALSE, 0x0, 0x0, 0x0);
					g_object_unref(old_buf);
				}
				width = gdk_pixbuf_get_width(pixbuf);
				height = gdk_pixbuf_get_height(pixbuf);
				stride = gdk_pixbuf_get_rowstride(pixbuf);
				widget_data->setting_data->tagger_setting.image_pixels =
					(uint8*)malloc(height * stride);
				file_pixels = gdk_pixbuf_get_pixels(pixbuf);
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
				{
					int i;
					for(i=0; i<width * height; i++)
					{
						uint8 swap = widget_data->setting_data->tagger_setting.image_pixels[i*4];
						widget_data->setting_data->tagger_setting.image_pixels[i*4]
							= widget_data->setting_data->tagger_setting.image_pixels[i*4+2];
						widget_data->setting_data->tagger_setting.image_pixels[i*4+2] = swap;
					}
				}
#endif
				(void)memcpy(widget_data->setting_data->tagger_setting.image_pixels,
						file_pixels, height * stride);
				widget_data->setting_data->tagger_setting.image_width = width;
				widget_data->setting_data->tagger_setting.image_height = height;
				g_object_unref(pixbuf);
			}
			g_free(path);
		}
		break;
	}

	gtk_widget_queue_draw(widget_data->tagger_image_viewer);
}

static void TaggerInputLayerChanged(GtkWidget* combo, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data)->app);

	if(canvas != NULL)
	{
		char *text;

#if GTK_MAJOR_VERSION <= 2
		text = gtk_combo_box_get_active_text(GTK_COMBO_BOX(combo));
#else
		text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
#endif

		widget_data->setting_data->tagger_setting.source_layer =
			SearchLayer(canvas->layer, text);

		UpdateTaggerInputImage(widget_data);

		g_free(text);
	}
}

static void TaggerInputImageChanged(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	widget_data->tagger_input_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "button_id"));
	gtk_widget_set_sensitive(widget_data->tagger_image_file_button,
			widget_data->tagger_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE);
	UpdateTaggerInputImage(widget_data);
}

static void TaggerInputFileChanged(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	UpdateTaggerInputImage(widget_data);
}

static gboolean DisplayTaggerImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	cairo_matrix_t matrix;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(widget_data->setting_data->tagger_setting.image_pixels != NULL)
	{
		double scale_width,	scale_height;
		scale_width = (double)widget_data->setting_data->tagger_setting.image_width / allocate.width;
		scale_height = (double)widget_data->setting_data->tagger_setting.image_height / allocate.height;
		image_scale = (scale_width < scale_height) ? scale_width : scale_height;

#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		if(widget_data->tagger_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE)
		{
			int i;
			for(i=0; i<widget_data->setting_data->tagger_setting.image_width * widget_data->setting_data->tagger_setting.image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->tagger_setting.image_pixels[i*4];
				widget_data->setting_data->tagger_setting.image_pixels[i*4] = widget_data->setting_data->tagger_setting.image_pixels[i*4+2];
				widget_data->setting_data->tagger_setting.image_pixels[i*4+2] = swap;
			}
		}
#endif
		cairo_matrix_init_scale(&matrix, 1 / image_scale, 1 / image_scale);
		surface = cairo_image_surface_create_for_data(widget_data->setting_data->tagger_setting.image_pixels,
			CAIRO_FORMAT_ARGB32, widget_data->setting_data->tagger_setting.image_width,
				widget_data->setting_data->tagger_setting.image_height, 4 * widget_data->setting_data->tagger_setting.image_width);
		pattern = cairo_pattern_create_for_surface(surface);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_pattern_destroy(pattern);
		cairo_surface_destroy(surface);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		if(widget_data->tagger_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE)
		{
			int i;
			for(i=0; i<widget_data->setting_data->tagger_setting.image_width * widget_data->setting_data->tagger_setting.image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->tagger_setting.image_pixels[i*4];
				widget_data->setting_data->tagger_setting.image_pixels[i*4] = widget_data->setting_data->tagger_setting.image_pixels[i*4+2];
				widget_data->setting_data->tagger_setting.image_pixels[i*4+2] = swap;
			}
		}
#endif
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

#define TIME_TO_SLEEP_PER_LOOP 100

int UpdateTaggerWatcher(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	WATCH_STD_OUT *watcher = &widget_data->tagger_watcher;
	if(watcher->info != NULL && watcher->text_view != NULL)
	{
		int redraw = FALSE;
		int i;

		for(i=0; i<sizeof(watcher->info)/sizeof(watcher->info[0]); i++)
		{
			if(watcher->info[i] != NULL)
			{
				GtkTextBuffer *text_buffer;
				GtkTextIter end_iter;
				if(watcher->info[i][0] == '(')
				{
					double rate;
					char tag_text[1024];
					char print_text[1024];
					(void)sscanf(watcher->info[i], "(%lf) %s", &rate, tag_text);
					text_buffer =  gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->tagger_result));
					if(widget_data->num_tags == 0)
					{
						(void)strcpy(print_text, tag_text);
					}
					else
					{
						(void)sprintf(print_text, ", %s", tag_text);
					}
					gtk_text_buffer_get_end_iter(text_buffer, &end_iter);
					gtk_text_buffer_insert(text_buffer, &end_iter, print_text, -1);
					gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(widget_data->tagger_result), &end_iter, 0, TRUE, 0.0, 0.5);
					widget_data->num_tags++;
				}

				text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->tagger_stdout));
				gtk_text_buffer_get_end_iter(text_buffer, &end_iter);
				gtk_text_buffer_insert(text_buffer, &end_iter, watcher->info[i], -1);
				gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(widget_data->tagger_stdout), &end_iter, 0, TRUE, 0.0, 0.5);
				g_free(watcher->info[i]);

				watcher->info[i] = NULL;
				redraw = TRUE;
			}
		}
		if(redraw)
		{
			// gtk_widget_send_expose(watcher->text_view, gdk_event_get());
			gdk_window_process_updates(widget_data->tagger_result->window, TRUE);
			gdk_window_process_updates(widget_data->tagger_stdout->window, TRUE);
		}
	}

	watcher->timer_id = 0;
	return FALSE;
}

void TaggerWatcherAddTextViewer(const char* info, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	WATCH_STD_OUT *watcher = &widget_data->tagger_watcher;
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
				UpdateTaggerWatcher(widget_data);
				break;
			}
		}
	}
}

static int WatchTaggerThread(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	clock_t current_time;

	if(widget_data->tagger_watcher.thread_end || widget_data->tagger_kill_timer / CLOCKS_PER_SEC >= TAGGER_KILL_TIME)
	{
		STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
		main_widget = widget_data->main_widget;
		widget_data->tagger_watcher.thread_end = TRUE;
		gtk_widget_set_sensitive(main_widget->upscale.upscale_button, TRUE);
		gtk_widget_set_sensitive(main_widget->generate_button, TRUE);
		gtk_widget_set_sensitive(main_widget->extention.tagger_execute_button, TRUE);
		(void)remove(widget_data->tagger_image_file_path);
		free(widget_data->tagger_image_file_path);
		widget_data->tagger_image_file_path = NULL;
		return FALSE;
	}

	current_time = clock();
	widget_data->tagger_kill_timer += (unsigned int)(current_time - widget_data->tagger_before_time);
	widget_data->tagger_before_time = current_time;

	return TRUE;
}

#define TAGGER_IMAGE_FILE_NAME "deepdanbooru/tagger.png"

static void TaggerExecuteButtonClicked(GtkWidget* button, STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	STABLE_DIFFUSION_PLUGIN_WIDGET *main_widget;
	STABLE_DIFFUSION_PLUGIN_DATA *main_data;
	ARGUMENTS arguments;
	ENVIRONMENTS environments;
	char path[4096];

	main_widget = widget_data->main_widget;
	main_data = widget_data->main_data;

	(void)sprintf(path, "%s/" TAGGER_IMAGE_FILE_NAME, main_data->scripts_path);
	widget_data->tagger_image_file_path = strdup(path);
	GetTaggerCommand(widget_data->setting_data, main_data->python_path,
		main_data->scripts_path, widget_data->tagger_image_file_path, &arguments, &environments);

	(void)getcwd(path, sizeof(path));

	if(arguments.num_arguments > 0)
	{
		GtkTextBuffer *buffer;

		widget_data->num_tags = 0;
		widget_data->tagger_kill_timer = 0;
		widget_data->tagger_before_time = clock();
		gtk_widget_set_sensitive(main_widget->upscale.upscale_button, FALSE);
		gtk_widget_set_sensitive(main_widget->generate_button, FALSE);
		gtk_widget_set_sensitive(main_widget->extention.tagger_execute_button, FALSE);
		buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->tagger_result));
		gtk_text_buffer_set_text(buffer, "", -1);
		buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget_data->tagger_stdout));
		gtk_text_buffer_set_text(buffer, "", -1);

		InitializeWatchStdOut(&widget_data->tagger_watcher, widget_data->tagger_stdout, arguments.arguments,
			environments.environments, TaggerWatcherAddTextViewer, widget_data, NULL, NULL);
		WatcherStartCommand(&widget_data->tagger_watcher, main_widget->data->python_path, widget_data);

		// (void)g_idle_add((GSourceFunc)WatchTaggerThread, widget_data);
		(void)g_timeout_add(100, (GSourceFunc)WatchTaggerThread, widget_data);
	}
	ReleaseArguments(&arguments);
	ReleasePythonEnvironments(&environments);

	chdir(path);
}

GtkWidget* MakeTaggerWidget(STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	GtkWidget *main_box;
	GtkWidget *hbox, *vbox;
	GtkWidget *combo;
	GtkWidget *control;
	GtkWidget *layout;
	GtkWidget *radio_buttons[4];
	GtkAdjustment *adjustment;

	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	main_box = gtk_hbox_new(FALSE, 0);

	vbox = gtk_vbox_new(FALSE, 0);

#if GTK_MAJOR_VERSION <= 2
	combo = gtk_combo_box_new_text();
	gtk_combo_box_append_text(GTK_COMBO_BOX(combo), "deep danbooru");
	gtk_combo_box_append_text(GTK_COMBO_BOX(combo), "wd");
#else
	combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "deep danbooru");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "wd");
#endif
	(void)g_signal_connect(G_OBJECT(combo), "changed", G_CALLBACK(TaggerTypeChanged), widget_data);
	gtk_combo_box_set_active(GTK_COMBO_BOX(combo), widget_data->setting_data->tagger_setting.type);
	gtk_box_pack_start(GTK_BOX(vbox), combo, FALSE, FALSE, 0);

	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->tagger_setting.threshold * 100, 0.0, 100.0, 1, 0, 0));
	control = SpinScaleNew(adjustment, "Threshold", 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed", G_CALLBACK(TaggerThresholdChanged), &widget_data->setting_data->tagger_setting);
	gtk_box_pack_start(GTK_BOX(vbox), control, FALSE, FALSE, 0);

	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS] = gtk_radio_button_new_with_label(NULL, "Input Image from Canvas");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_CANVAS));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "toggled",
		G_CALLBACK(TaggerInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(vbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from Layer");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_LAYER));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "toggled",
		G_CALLBACK(TaggerInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	combo = gtk_combo_box_new_text();
#else
	combo = gtk_combo_box_text_new();
#endif
	widget_data->tagger_layer_selector = combo;
	InitializeLayerSelector(combo, canvas);
	gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from File");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_FILE));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "toggled",
		G_CALLBACK(TaggerInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE], FALSE, FALSE, 0);
	widget_data->tagger_image_file_button = gtk_file_chooser_button_new("Select Image File", GTK_FILE_CHOOSER_ACTION_OPEN);
	(void)g_signal_connect(G_OBJECT(widget_data->tagger_image_file_button), "selection-changed",
		G_CALLBACK(TaggerInputFileChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), widget_data->tagger_image_file_button, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), vbox, FALSE, FALSE, 0);

	widget_data->tagger_execute_button = control = gtk_button_new_with_label("Execute");
	(void)g_signal_connect(G_OBJECT(control), "clicked", G_CALLBACK(TaggerExecuteButtonClicked), widget_data);
	gtk_box_pack_start(GTK_BOX(vbox), control, FALSE, FALSE, 0);

	layout = gtk_scrolled_window_new(NULL, NULL);
	widget_data->tagger_stdout = gtk_text_view_new();
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(layout), widget_data->tagger_stdout);
	gtk_box_pack_start(GTK_BOX(vbox), layout, FALSE, FALSE, 0);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(layout), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(widget_data->tagger_stdout), GTK_WRAP_WORD);

	layout = gtk_scrolled_window_new(NULL, NULL);
	widget_data->tagger_result = gtk_text_view_new();
	gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(layout), widget_data->tagger_result);
	gtk_box_pack_start(GTK_BOX(vbox), layout, TRUE, TRUE, 3);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(layout), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(widget_data->tagger_result), GTK_WRAP_WORD);

	widget_data->tagger_image_viewer = gtk_drawing_area_new();
	gtk_widget_set_events(widget_data->tagger_image_viewer, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(widget_data->tagger_image_viewer, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(widget_data->tagger_image_viewer), "expose_event",
			G_CALLBACK(DisplayTaggerImage), widget_data);
#else
	(void)g_signal_connect(G_OBJECT(widget_data->tagger_image_viewer), "draw",
			G_CALLBACK(DisplayTaggerImage), widget_data);
#endif
	gtk_box_pack_start(GTK_BOX(main_box), widget_data->tagger_image_viewer, TRUE, TRUE, 0);

	return main_box;
}

GtkWidget* MakeExtentionWidget(
	STABLE_DIFFUSION_EXTENTION_WIDGET* widget_data,
	const char* lang_file_path,
	void* main_data,
	void* main_widget
)
{
	GtkWidget *tab;
	GtkWidget *label;
	GtkWidget *setting;

	if(widget_data->initialized == FALSE)
	{
		InitializeExtentionWidget(widget_data, NULL, main_data, main_widget);
	}

	tab = gtk_notebook_new();
	label = gtk_label_new("Control Net");
	setting = MakeControlNetWidget(widget_data);
	gtk_notebook_append_page(GTK_NOTEBOOK(tab), setting, label);

	label = gtk_label_new("EasyNegative & VAE");
	setting = MakeEasyNegativeVaeWidget(widget_data);
	gtk_notebook_append_page(GTK_NOTEBOOK(tab), setting, label);

	label= gtk_label_new("LoRA");
	setting = MakeLoraWidget(widget_data);
	gtk_notebook_append_page(GTK_NOTEBOOK(tab), setting, label);

	label = gtk_label_new("Tagger");
	setting = MakeTaggerWidget(widget_data);
	gtk_notebook_append_page(GTK_NOTEBOOK(tab), setting, label);

	return tab;
}

static void UpdateLineArtInputImage(STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	switch(widget_data->image_input_type)
	{
	case STABLE_DIFFUSION_INPUT_TYPE_CANVAS:
		free(widget_data->setting_data->input_pixel_data);
		if(canvas == NULL)
		{
			widget_data->setting_data->input_pixel_data = NULL;
			widget_data->setting_data->image_width = 0;
			widget_data->setting_data->image_height = 0;
		}
		else
		{
			widget_data->setting_data->input_pixel_data =
				(unsigned char*)malloc(canvas->stride * canvas->height);
			(void)memcpy(widget_data->setting_data->input_pixel_data,
				canvas->mixed_layer->pixels, canvas->stride * canvas->height);
			widget_data->setting_data->image_width = canvas->width;
			widget_data->setting_data->image_height = canvas->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_LAYER:
		free(widget_data->setting_data->input_pixel_data);
		if(widget_data->setting_data->source_layer == NULL)
		{
			widget_data->setting_data->input_pixel_data = NULL;
			widget_data->setting_data->image_width = 0;
			widget_data->setting_data->image_height = 0;
		}
		else
		{
			LAYER *layer = (LAYER*)widget_data->setting_data->source_layer;
			widget_data->setting_data->input_pixel_data =
				(unsigned char*)malloc(layer->stride * layer->height);
			(void)memcpy(widget_data->setting_data->input_pixel_data,
				layer->pixels, layer->stride * layer->height);
			widget_data->setting_data->image_width = layer->width;
			widget_data->setting_data->image_height = layer->height;
		}
		break;
	case STABLE_DIFFUSION_INPUT_TYPE_FILE:
		free(widget_data->setting_data->input_pixel_data);
		widget_data->setting_data->input_pixel_data = NULL;
		{
			char *path = gtk_file_chooser_get_filename_utf8(
				GTK_FILE_CHOOSER(widget_data->image_file_chooser));
			GdkPixbuf *pixbuf, *old_buf;
			int width, height, stride;
			uint8 *file_pixels;

			pixbuf = gdk_pixbuf_new_from_file_utf8(path, NULL);
			if(pixbuf != NULL)
			{
				if(gdk_pixbuf_get_has_alpha(pixbuf) == FALSE)
				{
					old_buf = pixbuf;
					pixbuf = gdk_pixbuf_add_alpha(pixbuf, FALSE, 0x0, 0x0, 0x0);
					g_object_unref(old_buf);
				}
				width = gdk_pixbuf_get_width(pixbuf);
				height = gdk_pixbuf_get_height(pixbuf);
				stride = gdk_pixbuf_get_rowstride(pixbuf);
				widget_data->setting_data->input_pixel_data =
					(uint8*)malloc(height * stride);
				file_pixels = gdk_pixbuf_get_pixels(pixbuf);
//#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
#if 0
				{
					int i;
					for(i=0; i<width * height; i++)
					{
						uint8 swap = widget_data->setting_data->control_net_setting.input_pixel_data[i*4];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4]
							= widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2];
						widget_data->setting_data->control_net_setting.input_pixel_data[i*4+2] = swap;
					}
				}
#endif
				(void)memcpy(widget_data->setting_data->input_pixel_data,
						file_pixels, height * stride);
				widget_data->setting_data->image_width = width;
				widget_data->setting_data->image_height = height;
				g_object_unref(pixbuf);
			}
			g_free(path);
		}
		break;
	}

	gtk_widget_queue_draw(widget_data->source_image_viewer);
}

static void LineArtInputLayerChanged(GtkWidget* combo, STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data)->app);

	if(canvas != NULL)
	{
		char *text;

#if GTK_MAJOR_VERSION <= 2
		text = gtk_combo_box_get_active_text(GTK_COMBO_BOX(combo));
#else
		text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
#endif

		widget_data->setting_data->source_layer =
			SearchLayer(canvas->layer, text);

		UpdateLineArtInputImage(widget_data);

		g_free(text);
	}
}

static void LineArtInputImageChanged(GtkWidget* button, STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	if(GTK_IS_TOGGLE_BUTTON(button))
	{
		if(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
		{
			widget_data->image_input_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "button_id"));
		}
	}
	gtk_widget_set_sensitive(widget_data->image_file_chooser,
				widget_data->image_input_type == STABLE_DIFFUSION_INPUT_TYPE_FILE);
	UpdateLineArtInputImage(widget_data);
}

static void LineArtInputFileChanged(GtkWidget* button, STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	UpdateLineArtInputImage(widget_data);
}

static gboolean DisplayLineArtInputImage(GtkWidget* widget, GdkEventExpose* event_info, STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	GtkAllocation allocate;
	cairo_t *cairo_p;
	cairo_pattern_t *pattern;
	cairo_surface_t *surface;
	cairo_matrix_t matrix;
	double image_scale;

#if GTK_MAJOR_VERSION <= 2
	cairo_p = gdk_cairo_create(event_info->window);
	allocate = widget->allocation;
#else
	cairo_p = (cairo_t*)event_info;
	gtk_widget_get_allocation(widget, &allocate);
#endif

	if(widget_data->setting_data->input_pixel_data != NULL)
	{
		double scale_width,	scale_height;
		scale_width = (double)widget_data->setting_data->image_width / allocate.width;
		scale_height = (double)widget_data->setting_data->image_height / allocate.height;
		image_scale = (scale_width < scale_height) ? scale_width : scale_height;

#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0; i<widget_data->setting_data->image_width * widget_data->setting_data->image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->input_pixel_data[i*4];
				widget_data->setting_data->input_pixel_data[i*4]
					= widget_data->setting_data->input_pixel_data[i*4+2];
				widget_data->setting_data->input_pixel_data[i*4+2] = swap;
			}
		}
#endif
		cairo_matrix_init_scale(&matrix, 1 / image_scale, 1 / image_scale);
		surface = cairo_image_surface_create_for_data(widget_data->setting_data->input_pixel_data,
			CAIRO_FORMAT_ARGB32, widget_data->setting_data->image_width,
				widget_data->setting_data->image_height, 4 * widget_data->setting_data->image_width);
		pattern = cairo_pattern_create_for_surface(surface);
		cairo_pattern_set_matrix(pattern, &matrix);
		cairo_set_source(cairo_p, pattern);
		cairo_paint(cairo_p);
		cairo_pattern_destroy(pattern);
		cairo_surface_destroy(surface);
#if defined(USE_BGR_COLOR_SPACE) && USE_BGR_COLOR_SPACE != 0
		{
			int i;
			for(i=0; i<widget_data->setting_data->image_width * widget_data->setting_data->image_height; i++)
			{
				uint8 swap;
				swap = widget_data->setting_data->input_pixel_data[i*4];
				widget_data->setting_data->input_pixel_data[i*4]
					= widget_data->setting_data->input_pixel_data[i*4+2];
				widget_data->setting_data->input_pixel_data[i*4+2] = swap;
			}
		}
#endif
	}

#if GTK_MAJOR_VERSION <= 2
	cairo_destroy(cairo_p);
#endif

	return TRUE;
}

GtkWidget* MakeLineArtWidget(STABLE_DIFFUSION_LINE_ART_WIDGET* widget_data)
{
	DRAW_WINDOW *canvas;
	GtkWidget *main_box;
	GtkWidget *setting_box;
	GtkWidget *vbox, *hbox;
	GtkWidget *label;
	GtkWidget *control;
	GtkWidget *combo;
	GtkWidget *box;
	GtkWidget *radio_buttons[4];

	GtkTextBuffer *text_buffer;
	GtkAdjustment *adjustment;

	const char default_negative_prompt[] = "sketch, lowres, error, extra digit, fewer digits, cropped, worst quality,"
			"low quality, normal quality, jpeg artifacts, blurry";

	canvas = GetActiveDrawWindow(((STABLE_DIFFUSION_PLUGIN_DATA*)widget_data->main_data)->app);

	main_box = gtk_hbox_new(FALSE, 0);

	setting_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), setting_box, FALSE, FALSE, 0);

	label = gtk_label_new("Prompt");
	gtk_box_pack_start(GTK_BOX(setting_box), label, FALSE, FALSE, 0);

	widget_data->prompt_editor = control = gtk_text_view_new();
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	label = gtk_label_new("Negative Prompt");
	gtk_box_pack_start(GTK_BOX(setting_box), label, FALSE, FALSE, 0);

	widget_data->negative_prompt_editor = control = gtk_text_view_new();
	text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(control));
	gtk_text_buffer_set_text(text_buffer, default_negative_prompt, -1);
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->conditioning_scale,
					0.1, 2, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "Conditioning scale", 1);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(AdjustmentFloatValueChanged), &widget_data->setting_data->conditioning_scale);
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(widget_data->setting_data->lora_scale,
					0.1, 2.0, 0.1, 0, 0));
	control = SpinScaleNew(adjustment, "LoRA scale", 1);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(AdjustmentFloatValueChanged), &widget_data->setting_data->lora_scale);
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	control = MakeModelFileChooserButton(&widget_data->setting_data->model_file_path,
					"Model File");
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	control = MakeModelFileChooserButton(&widget_data->setting_data->lora_file_path,
					"LoRA File");
	gtk_box_pack_start(GTK_BOX(setting_box), control, FALSE, FALSE, 0);

	vbox = gtk_vbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS] = gtk_radio_button_new_with_label(NULL, "Input Image from Canvas");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_CANVAS));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS]), "toggled",
		G_CALLBACK(LineArtInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(vbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from Layer");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_LAYER));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER]), "toggled",
		G_CALLBACK(LineArtInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	combo = gtk_combo_box_new_text();
#else
	combo = gtk_combo_box_text_new();
#endif
	widget_data->layer_selector = combo;
	InitializeLayerSelector(combo, canvas);
	gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	hbox = gtk_hbox_new(FALSE, 0);
	radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE] = gtk_radio_button_new_with_label(
		gtk_radio_button_get_group(GTK_RADIO_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS])), "Input Image from File");
	g_object_set_data(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "button_id",
			GINT_TO_POINTER(STABLE_DIFFUSION_INPUT_TYPE_FILE));
	(void)g_signal_connect(G_OBJECT(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), "toggled",
		G_CALLBACK(LineArtInputImageChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE], FALSE, FALSE, 0);
	widget_data->image_file_chooser = gtk_file_chooser_button_new("Select Image File", GTK_FILE_CHOOSER_ACTION_OPEN);
	(void)g_signal_connect(G_OBJECT(widget_data->image_file_chooser), "selection-changed",
		G_CALLBACK(LineArtInputFileChanged), widget_data);
	gtk_box_pack_start(GTK_BOX(hbox), widget_data->image_file_chooser, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

	if(canvas == NULL)
	{
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_CANVAS], FALSE);
		gtk_widget_set_sensitive(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_LAYER], FALSE);
		gtk_widget_set_sensitive(combo, FALSE);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(radio_buttons[STABLE_DIFFUSION_INPUT_TYPE_FILE]), TRUE);
		widget_data->image_input_type = STABLE_DIFFUSION_INPUT_TYPE_FILE;
	}

	widget_data->source_image_viewer = gtk_drawing_area_new();
	gtk_widget_set_events(widget_data->source_image_viewer, GDK_EXPOSURE_MASK);
	gtk_widget_set_size_request(widget_data->source_image_viewer, IMAGE_VIEW_SIZE, IMAGE_VIEW_SIZE);
#if GTK_MAJOR_VERSION <= 2
	(void)g_signal_connect(G_OBJECT(widget_data->source_image_viewer), "expose_event",
			G_CALLBACK(DisplayLineArtInputImage), widget_data);
#else
	(void)g_signal_connect(G_OBJECT(widget_data->source_image_viewer), "draw",
			G_CALLBACK(DisplayLineArtInputImage), widget_data);
#endif
	gtk_box_pack_start(GTK_BOX(vbox), widget_data->source_image_viewer, TRUE, TRUE, 0);

	gtk_box_pack_start(GTK_BOX(main_box), vbox, FALSE, FALSE, 0);


	return main_box;
}
