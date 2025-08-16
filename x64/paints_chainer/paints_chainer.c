// Visual Studio 2005ˆÈ~‚Å‚ÍŒÃ‚¢‚Æ‚³‚ê‚éŠÖ”‚ðŽg—p‚·‚é‚Ì‚Å
	// Œx‚ªo‚È‚¢‚æ‚¤‚É‚·‚é
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
#endif

#include <string.h>
#include <zlib.h>
#include <numpy/arrayobject.h>
#include "python_environment.h"
#include "../../plug_in.h"
#include "../../memory_stream.h"
#include "../../image_read_write.h"
#include "../../gui/GTK/gtk_widgets.h"
#include "paints_chainer.h"
#include "colorize.h"

typedef struct _PLUG_IN_WIDGETS
{
	PLUG_IN_VALUES *values;
	GtkWidget *dialog;
	GtkWidget *detail_box;
	GtkWidget *detail;
} PLUG_IN_WIDGETS;

static void AddPaintsChainerHistory(DRAW_WINDOW* canvas, LAYER* new_layer, const char* plug_in_name)
{
	MEMORY_STREAM *stream = CreateMemoryStream(canvas->stride * canvas->height);
	guint32 data_size;

	data_size = (guint32)strlen(new_layer->name) + 1;
	(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
	(void)MemWrite(new_layer->name, 1, data_size, stream);

	if(new_layer->prev != NULL)
	{
		data_size = (guint32)strlen(new_layer->prev->name) + 1;
		(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
		(void)MemWrite(new_layer->prev->name, 1, data_size, stream);
	}
	else
	{
		data_size = 0;
		(void)MemWrite(&data_size, sizeof(data_size), 1, stream);
	}

	WritePNGStream((void*)stream, (stream_func_t)MemWrite, NULL,
		new_layer->pixels, new_layer->width, new_layer->height, new_layer->stride,
			new_layer->channel, 0, Z_DEFAULT_COMPRESSION
	);

	AddPlugInHistory(canvas, plug_in_name, stream->buff_ptr, stream->data_point);

	(void)DeleteMemoryStream(stream);
}

static void TargetLayerChanged(GtkWidget* combo, PLUG_IN_WIDGETS* widgets)
{
	LAYER *layer;
	gchar *name;

	name = gtk_combo_box_get_active_text(GTK_COMBO_BOX(combo));
	for(layer = widgets->values->target_canvas->layer;
		layer != NULL; layer = layer->next)
	{
		if(strcmp(layer->name, name) == 0)
		{
			widgets->values->line_layer = layer;
		}
	}

	g_free(name);
}

static GtkWidget* DetailSettingWidgetNew(
	int line_layer_is_canvas,
	DRAW_WINDOW* canvas,
	LAYER* target_layer,
	PLUG_IN_WIDGETS* widgets
)
{
	GtkWidget *box;

	box = gtk_vbox_new(FALSE, 0);

	if(line_layer_is_canvas == FALSE)
	{
		GtkWidget *combo;
		GtkWidget *hbox;
		GtkWidget *label;
		LAYER *layer;
		int count = 0;
		int active;

#if GTK_MAJOR_VERSION <= 2
		combo = gtk_combo_box_new_text();
#else
		combo = gtk_combo_box_text_new();
#endif

		for(layer = canvas->layer; layer != NULL; layer = layer->next, count++)
		{
#if GTK_MAJOR_VERSION <= 2
			gtk_combo_box_append_text(GTK_COMBO_BOX(combo), layer->name);
#else
			gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), layer->name);
#endif
			if(layer == target_layer)
			{
				active = count;
			}
		}

		hbox = gtk_hbox_new(FALSE, 0);
		label = gtk_label_new("Line Lyaer : ");
		gtk_combo_box_set_active(GTK_COMBO_BOX(combo), active);
		(void)g_signal_connect(G_OBJECT(combo), "changed",
			G_CALLBACK(TargetLayerChanged), widgets);

		gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
		gtk_box_pack_start(GTK_BOX(hbox), combo, TRUE, TRUE, 0);
		gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);
	}

	return box;
}

static void ChangeLineLyaerIsCanvas(GtkWidget* check_button, PLUG_IN_WIDGETS* widgets)
{
	widgets->values->line_layer_is_canvas = gtk_toggle_button_get_active(
		GTK_TOGGLE_BUTTON(check_button));
	gtk_widget_destroy(widgets->detail);
	widgets->detail = DetailSettingWidgetNew(widgets->values->line_layer_is_canvas,
		widgets->values->target_canvas, widgets->values->line_layer, widgets);
	gtk_box_pack_start(GTK_BOX(widgets->detail_box), widgets->detail, FALSE, FALSE, 0);
	gtk_widget_show_all(widgets->detail_box);
}

static void ChangeMaximumSize(GtkAdjustment* adjustment, PLUG_IN_WIDGETS* widgets)
{
	widgets->values->maximum_size = (int)gtk_adjustment_get_value(adjustment);
}

static void ErrorMessageBox(const char* utf8_message, APPLICATION* app)
{
	GtkWidget *dialog;

	dialog = gtk_message_dialog_new(GTK_WINDOW(app->widgets->window), GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, utf8_message);
	(void)gtk_dialog_run(GTK_DIALOG(dialog));
	gtk_widget_destroy(dialog);
}

G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{

#if defined(_WIN32) || defined(WIN32)
# define DIRECTORY_DELIMITER "\\"
#else
# define DIRECTORY_DELIMITER "/"
#endif

#define DEFAULT_MAXIMUM_SIZE 128
#define MAXIMUM_SIZE 2048
#define MINIMUM_SIZE 32
//#define GET_TEXT(s) (((label_str = gettext((s))) != NULL) ? label_str : (s))
#define GET_TEXT(s) (s)
	DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
	PLUG_IN_VALUES values = {0};
	PLUG_IN_WIDGETS widgets = {0};
	LAYER *layer;
	GtkAdjustment *adjustment;
	GtkWidget *dialog;
	GtkWidget *main_box;
	GtkWidget *hbox;
	GtkWidget *control;
	GtkWidget *reference_combo;
	GtkWidget *label;
	char str[1024];

	if(canvas == NULL)
	{
		return 0;
	}

	bindtextdomain("paints_chainer", ".");
	textdomain("paints_chainer");

	values.target_canvas = canvas;
	values.line_layer_is_canvas = TRUE;
	values.line_layer = canvas->active_layer;
	values.maximum_size = DEFAULT_MAXIMUM_SIZE;

	dialog = gtk_dialog_new_with_buttons(
		"Paints Chainer", GTK_WINDOW(app->widgets->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_STOCK_OK, GTK_RESPONSE_OK,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		NULL
	);

	main_box = gtk_vbox_new(FALSE, 0);
	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), main_box, FALSE, FALSE, 0);

	widgets.values = &values;
	control = gtk_check_button_new_with_label(GET_TEXT("Use Canvas as a Line Drawing"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control), values.line_layer_is_canvas);
	(void)g_signal_connect(G_OBJECT(control), "toggled",
		G_CALLBACK(ChangeLineLyaerIsCanvas), &widgets);
	gtk_box_pack_start(GTK_BOX(main_box), control, FALSE, FALSE, 0);
	widgets.detail_box = gtk_vbox_new(FALSE, 1);
	widgets.detail = DetailSettingWidgetNew(values.line_layer_is_canvas, values.target_canvas, values.line_layer, &widgets);
	gtk_box_pack_start(GTK_BOX(widgets.detail_box), widgets.detail, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), widgets.detail_box, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	(void)sprintf(str, "%s : ", GET_TEXT("Color Reference Layer"));
	label = gtk_label_new(str);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
#if GTK_MAJOR_VERSION <= 2
	reference_combo = gtk_combo_box_new_text();
#else
	reference_combo = gtk_combo_box_text_new();
#endif
	for(layer = canvas->layer; layer != NULL; layer = layer->next)
	{
#if GTK_MAJOR_VERSION <= 2
		gtk_combo_box_append_text(GTK_COMBO_BOX(reference_combo), layer->name);
#else
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(reference_combo), layer->name);
#endif
	}
	gtk_box_pack_start(GTK_BOX(hbox), reference_combo, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), hbox, FALSE, FALSE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	(void)sprintf(str, "%s :", GET_TEXT("maximum size"));
	label = gtk_label_new(str);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
	adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(values.maximum_size,
		MINIMUM_SIZE, MAXIMUM_SIZE, 4, 4, 0));
	control = gtk_spin_button_new(adjustment, 0, 0);
	(void)g_signal_connect(G_OBJECT(adjustment), "value_changed",
		G_CALLBACK(ChangeMaximumSize), &widgets);
	gtk_box_pack_start(GTK_BOX(hbox), control, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), hbox, FALSE, FALSE, 0);
	
	gtk_widget_show_all(dialog);

	if(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK)
	{
		LAYER *new_layer;
		char layer_name[4096];
		char python_path[4096];
		char paints_chainer_path[4096];
		int counter = 1;

		AutoSave(canvas);

		if(gtk_combo_box_get_active(GTK_COMBO_BOX(reference_combo)) > 0)
		{
			char *target_name;
			target_name = gtk_combo_box_get_active_text(GTK_COMBO_BOX(reference_combo));
			for(layer = canvas->layer; layer != NULL; layer = layer->next)
			{
				if(strcmp(target_name, layer->name) == 0)
				{
					values.reference_layer = layer;
					break;
				}
			}
		}

		(void)sprintf(python_path, "%s" DIRECTORY_DELIMITER "paints_chainer" DIRECTORY_DELIMITER
			"PortablePython3.6.5" DIRECTORY_DELIMITER "Python", app->current_path);
		(void)sprintf(paints_chainer_path, "%s" DIRECTORY_DELIMITER "paints_chainer", app->current_path);
		Colorize(&values, python_path, paints_chainer_path,
			(void (*)(const char*, void*))ErrorMessageBox, (void*)app);

		if(values.result != NULL)
		{
			do
			{
				(void)sprintf(layer_name, "%s %d", app->labels->menu.layer, counter);
				counter++;
			} while((new_layer = AddLayer(canvas, TYPE_NORMAL_LAYER, layer_name, canvas->active_layer)) == NULL);
			(void)memcpy(new_layer->pixels, values.result, new_layer->stride * new_layer->height);
		}
		else
		{
			ColorizeErrorMessage((void (*)(const char*, void*))ErrorMessageBox, (void*)app);
		}
		free(values.result);

		AddPaintsChainerHistory(canvas, new_layer, plug_in_name);
		UpdateDrawWindow(canvas);
	}

	gtk_widget_destroy(dialog);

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
	RemoveLayer(target);

	g_free(layer_name);
}

G_MODULE_EXPORT void Redo(DRAW_WINDOW* canvas, void* data, size_t data_length)
{
	MEMORY_STREAM stream = {(uint8*)data, 0, data_length, 1};
	LAYER *target;
	LAYER *prev = NULL;
	uint8 *pixels;
	gchar *layer_name;
	gchar *prev_name = NULL;
	guint32 data_size;
	gint32 width, height, stride;

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	layer_name = (gchar*)g_malloc(data_size);
	(void)MemRead(layer_name, 1, data_size, &stream);

	(void)MemRead(&data_size, sizeof(data_size), 1, &stream);
	if(data_size > 0)
	{
		prev_name = (gchar*)g_malloc(data_size);
		(void)MemRead(prev_name, 1, data_size, &stream);
		prev = SearchLayer(canvas->layer, prev_name);
	}

	target = AddLayer(canvas, TYPE_NORMAL_LAYER, layer_name, prev);
	pixels = ReadPNGStream(&stream, (stream_func_t)MemRead, &width, &height, &stride);

	(void)memcpy(target->pixels, pixels, target->width * target->height * target->channel);

	MemoryFree(pixels);
	g_free(prev_name);
	g_free(layer_name);

	UpdateDrawWindow(canvas);
}

#ifdef __cplusplus
}
#endif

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
#    pragma comment(lib, "gtk_libsd.lib")
#    pragma comment(lib, "Dnsapi.lib")
#    pragma comment(lib, "ws2_32.lib")
#    pragma comment(lib, "Shlwapi.lib")
#    pragma comment(lib, "imm32.lib")
#    pragma comment(lib, "../zlib.lib")
#    pragma comment(lib, "../libpng.lib")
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
