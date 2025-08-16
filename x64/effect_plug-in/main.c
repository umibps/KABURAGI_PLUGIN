#include <string.h>
#include <zlib.h>
#include "../../plug_in.h"
#include "../../image_read_write.h"
#include "../../memory_stream.h"
#include "../../gui/GTK/gtk_widgets.h"
#include "effect.h"

static void AddEffectHistory(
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

static int Progress(float rate, void* dummy)
{
	printf("%.2f\n", rate * 100);

	return 0;
}

G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{
	EFFECT effect;
	DRAW_WINDOW *canvas = GetActiveDrawWindow(app);
	GtkWidget *dialog;
	GtkWidget *hbox;
	uint8 *before_pixels;
	gint result;

	if(canvas == NULL)
	{
		return 0;
	}

	if(canvas->active_layer->layer_type != TYPE_NORMAL_LAYER)
	{
		return 0;
	}

	InitializeEffectFilter(&effect, canvas->active_layer);

	dialog = gtk_dialog_new_with_buttons("Effect",
		GTK_WINDOW(app->widgets->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_STOCK_OK, GTK_RESPONSE_OK,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		NULL
	);

	before_pixels = (uint8*)g_malloc(canvas->active_layer->stride * canvas->active_layer->height);
	(void)memcpy(before_pixels, canvas->active_layer->pixels, canvas->stride * canvas->height);

	hbox = EffectSettingWidgetNew(&effect);
	gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), hbox,
		FALSE, FALSE, 0);

	gtk_widget_show_all(dialog);

	while((result = gtk_dialog_run(GTK_DIALOG(dialog))) == GTK_RESPONSE_APPLY)
	{
		ApplyEffectFilter(&effect);
		canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_UNDER;
		gtk_widget_queue_draw(canvas->window);
	}
	if(result == GTK_RESPONSE_OK)
	{
		ApplyEffectFilter(&effect);
		AddEffectHistory(canvas, canvas->active_layer, before_pixels,
			canvas->active_layer->pixels, plug_in_name);
	}
	else if(result == GTK_RESPONSE_CANCEL)
	{
		(void)memcpy(canvas->active_layer->pixels, before_pixels, canvas->state * canvas->height);
	}

	canvas->flags |= DRAW_WINDOW_UPDATE_ACTIVE_UNDER;
	gtk_widget_queue_draw(canvas->window);

	g_free(before_pixels);

	gtk_widget_destroy(dialog);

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
