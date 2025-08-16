#include <gtk/gtk.h>
#include "application.h"
#include "initialize.h"

// Visual Studioならライブラリの指定
#ifdef _MSC_VER
# pragma comment(lib, "OpenAL32.lib")
# pragma comment(lib, "avcodec.lib")
# pragma comment(lib, "avdevice.lib")
# pragma comment(lib, "avfilter.lib")
# pragma comment(lib, "avformat.lib")
# pragma comment(lib, "avutil.lib")
# pragma comment(lib, "postproc.lib")
# pragma comment(lib, "swresample.lib")
# pragma comment(lib, "swscale.lib")

#ifdef _UNICODE
# if defined _M_IX86
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_IA64
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# else
#  pragma comment(linker,"/manifestdependency:\"type='win32' 
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' 
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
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
#    pragma comment(lib, "../gtk_libsd.lib")
#    pragma comment(lib, "../Dnsapi.lib")
#    pragma comment(lib, "../ws2_32.lib")
#    pragma comment(lib, "../Shlwapi.lib")
#    pragma comment(lib, "../imm32.lib")
#    pragma comment(lib, "../zlib.lib")
#    pragma comment(lib, "../libpng.lib")
#    pragma comment(lib, "../usp10.lib")
cairo_surface_t *
cairo_image_surface_create_from_png (const char	*filename)
{
	return 0;
}
/*
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMTD.lib")
#    pragma comment(lib, "../Dnsapi.lib")
#    pragma comment(lib, "../ws2_32.lib")
#    pragma comment(lib, "../pcre3d.lib")
#    pragma comment(lib, "../Shlwapi.lib")
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../expat.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../freetype.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-2.0.lib")
#    pragma comment(lib, "./../STATIC_LIB/giod.lib")
#    pragma comment(lib, "./../STATIC_LIB/glibd.lib")
#    pragma comment(lib, "./../STATIC_LIB/gmoduled.lib")
#    pragma comment(lib, "./../STATIC_LIB/gobjectd.lib")
#    pragma comment(lib, "./../STATIC_LIB/gthreadd.lib")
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
#    pragma comment(lib, "./../STATIC_LIB/libatk-1.0.a")
#    pragma comment(lib, "./../STATIC_LIB/libcairo.a")
#    pragma comment(lib, "./../STATIC_LIB/libcairo-gobject.a")
#    pragma comment(lib, "./../STATIC_LIB/libcairo-script-interpreter.a")
#    pragma comment(lib, "./../STATIC_LIB/libcharset.a")
#    pragma comment(lib, "./../STATIC_LIB/libexpat.a")
#    pragma comment(lib, "./../STATIC_LIB/libffi.a")
#    pragma comment(lib, "./../STATIC_LIB/libfontconfig.a")
#    pragma comment(lib, "./../STATIC_LIB/libfreetype.a")
#    pragma comment(lib, "./../STATIC_LIB/libgailutil.a")
#    pragma comment(lib, "./../STATIC_LIB/libgdk_pixbuf-2.0.a")
#    pragma comment(lib, "./../STATIC_LIB/libgdk-win32-2.0.a")
#    pragma comment(lib, "./../STATIC_LIB/libgio-2.0.a")
#    pragma comment(lib, "./../STATIC_LIB/libglib-2.0.a")
#    pragma comment(lib, "./../STATIC_LIB/libgmodule-2.0.a")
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

// デバッグモードでなければコマンドプロンプトは表示しない
#ifndef _DEBUG
//#  pragma comment(linker, "/subsystem:\"windows\" /entry:\"mainCRTStartup\"")
#endif

#endif



G_MODULE_EXPORT int Execute(APPLICATION* app, const char* plug_in_name, GModule* module)
{
	static APPLICATION application = {0};
	static LABEL label =
	{
		{"File", "Open", "File Open", "Directory Open"},
		{"Title", "Artist", "Album", "Duration"}
	};

	application.label = &label;

	// 音声デコーダの初期化
	av_register_all();

	// 初期化処理
	Initialize(&application);

	return 1;
}
