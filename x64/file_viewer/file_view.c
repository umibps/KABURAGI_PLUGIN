// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include <gtk/gtk.h>
#include "../../utils.h"
#include "../../image_read_write.h"
#include "../../tlg.h"
#include "../../gui/GTK/gtk_widgets.h"
#include "file_view.h"
#include "plug_in.h"
#include "label.h"
#include "memory.h"

static const int g_icon_sizes[] = {16, 32, 64, 128, 256, 512};
static const char *g_icon_size_text[] = {"16 x 16", "32 x 32", "64 x 64", "128 x 128",
	"256 x 256", "512 x 512"};

/*
 GetOriginalFormatThumbnailPixbuf関数
 引数
 utf8_path	: ファイルパス(UTF-8エンコード)
 icon_size	: 取得するピクセルデータ最大サイズ
 返り値
	正常終了:ピクセルデータ	異常終了:NULL
*/
static GdkPixbuf* GetOriginalFormatThumbnailPixbuf(const char* utf8_path, int icon_size)
{
	GdkPixbuf *pixbuf;
	FILE *fp;
	uint8 data[128] = {0};
	const char format_string[] = "Paint Soft KABURAGI";
	uint8 *png_data;
	uint8 *pixel_data;
	uint32 data32;
	uint8 data8 = 0;
	guint32 width, height, stride;
	char *path;
	int i;

	path = g_locale_from_utf8(utf8_path, -1, NULL, NULL, NULL);

	if((fp = fopen(path, "rb")) == NULL)
	{
		g_free(path);
		return NULL;
	}

	(void)fread(data, 1, sizeof(format_string), fp);
	if(strcmp(data, format_string) != 0)
	{
		g_free(path);
		(void)fclose(fp);
		return NULL;
	}

	(void)fseek(fp, 4, SEEK_CUR);
	(void)fread(&data8, sizeof(data8), 1, fp);
	if(data8 == FALSE)
	{
		g_free(path);
		(void)fclose(fp);
		return NULL;
	}

	if(fread(&data32, sizeof(data32), 1, fp) == 0)
	{
		g_free(path);
		(void)fclose(fp);
		return NULL;
	}

	if((png_data = ReadPNGStream((void*)fp, (stream_func_t)fread,
		&width, &height, &stride)) == NULL)
	{
		g_free(path);
		(void)fclose(fp);
		return NULL;
	}

	pixbuf = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
	pixel_data = gdk_pixbuf_get_pixels(pixbuf);
	for(i=0; i<(int)height; i++)
	{
		(void)memcpy(&pixel_data[i*stride], &png_data[i*stride], stride);
	}

	if(width != icon_size && height != icon_size)
	{
		GdkPixbuf *old_buf = pixbuf;
		pixbuf = gdk_pixbuf_scale_simple(old_buf, icon_size, icon_size,
			GDK_INTERP_NEAREST);
		g_object_unref(old_buf);
	}

	MEM_FREE_FUNC(png_data);
	(void)fclose(fp);
	g_free(path);

	return pixbuf;
}

/*
 GetFilePixbuf関数
 指定されたファイルパスのピクセルデータを取得する
 引数
 utf8_path	: ファイルパス(UTF-8エンコード)
 icon_size	: 取得するピクセルデータの最大サイズ
 返り値
	ピクセルデータ (失敗したらNULL)
*/
static GdkPixbuf* GetFilePixbuf(const char* utf8_path, int icon_size)
{
	GdkPixbuf *buffer = NULL;
	const char *extention = utf8_path;
	const char *pointer;

	for(pointer = utf8_path; *pointer != '\0'; pointer = g_utf8_next_char(pointer))
	{
		if(*pointer == '.')
		{
			extention = pointer;
		}
	}

	if(StringCompareIgnoreCase(extention, ".kab") == 0)
	{
		buffer = GetOriginalFormatThumbnailPixbuf(utf8_path, icon_size);
	}
	else if(StringCompareIgnoreCase(extention, ".tlg") == 0)
	{
		FILE *fp;
		uint8 *pixel_data;
		uint8 *dst_data;
		gchar *path;
		int width, height, channel;
		int stride;
		int i;

		path = g_locale_from_utf8(utf8_path, -1, NULL, NULL, NULL);
		if((fp = fopen(path, "rb")) == NULL)
		{
			g_free(path);
			return NULL;
		}

		if((pixel_data = ReadTlgStream((void*)fp, (size_t (*)(void*, size_t, size_t, void*))fread,
			(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, &width, &height, &channel)) == NULL)
		{
			g_free(path);
			(void)fclose(fp);
			return NULL;
		}

		stride = width * channel;
		buffer = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
		dst_data = gdk_pixbuf_get_pixels(buffer);
		for(i=0; i<height; i++)
		{
			(void)memcpy(&dst_data[i*stride], &pixel_data[i*stride], stride);
		}

		if(width != icon_size && height != icon_size)
		{
			GdkPixbuf *old_buf = buffer;
			buffer = gdk_pixbuf_scale_simple(old_buf, icon_size, icon_size,
				GDK_INTERP_NEAREST);
			g_object_unref(old_buf);
		}

		(void)fclose(fp);
		g_free(path);
	}
	else
	{
		buffer = gdk_pixbuf_new_from_file_at_size(
			utf8_path, icon_size, icon_size, NULL);
	}

	return buffer;
}

/*
* AppendFileItem関数
* ビューにファイルを追加
* 引数
* icon_view	: リストビューウィジェット
* utf8_path	: 追加するファイルのパス(UTF-8エンコード)
* icon_size	: アイコンの最大サイズ
*/
static gboolean AppendFileItem(GtkWidget* icon_view, const char* path, int icon_size)
{
	GtkListStore *store;
	GtkTreeIter iter;
	GdkPixbuf *icon;
	GList *path_list;
	GList *last;
	gchar *name;

	if((icon = GetFilePixbuf(path, icon_size)) == NULL)
	{
		return FALSE;
	}

	path_list = (GList*)g_object_get_data(G_OBJECT(icon_view), "path_list");
	last = g_list_last(path_list);
	last->data = (FILE_ITEM*)MemoryAllocate(sizeof(FILE_ITEM));
	((FILE_ITEM*)last->data)->file_path = g_strdup(path);

	store = GTK_LIST_STORE(gtk_icon_view_get_model(GTK_ICON_VIEW(icon_view)));
	(void)g_list_append(path_list, NULL);

	name = g_path_get_basename(path);
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, FILE_VIEW_COLUMN_ID_ICON, icon,
		FILE_VIEW_COLUMN_ID_NAME, name, -1);
	g_object_unref(icon);
	g_free(name);

	return TRUE;
}

static int GetCanvasIndex(APPLICATION* app, const char* path)
{
	int i;

	for(i=0; i<app->window_num; i++)
	{
		int same_path = TRUE;
		int same_name = TRUE;
		const char *src = app->draw_window[i]->file_path;
		const char *compare = path;

		if(src == NULL || app->draw_window[i]->file_name == NULL)
		{
			continue;
		}

		while(*src != '\0')
		{
			if(*compare != *src)
			{
				same_path = FALSE;
				break;
			}
			src++;
			compare++;
		}

		if(same_path != FALSE)
		{
			return i;
		}
	}

	return -1;
}

/*
* FileViewDoubleClicked関数
* ファイルがダブルクリックされた時に呼び出される
* 引数
* icon_view	: リストビューウィジェット
* path		: アクティブなパス
* plug_in	: プラグインを管理する構造体
*/
void FileViewDoubleClicked(
	GtkWidget* icon_view,
	GtkTreePath* path,
	PLUG_IN_DATA* plug_in
)
{
	// ダブルクリックされたアイテムのインデックス
	gint *indexes;

	// ダブルクリックされたアイテムのインデックスを取得
	indexes = gtk_tree_path_get_indices(path);
	if(indexes != NULL)
	{	// 取得成功したので画像データを読み込み
		GList *path_list;
		FILE_ITEM *item;
		// 読み込むファイルのパス
		char *file_path = NULL;
		// ループ内でのカウンタ
		int count = 0;

		if((path_list = (GList*)g_object_get_data(G_OBJECT(icon_view), "path_list")) == NULL)
		{
			return;
		}

		// 取得したインデックスに相当するデータを探す
		item = (FILE_ITEM*)g_list_nth_data(path_list, indexes[0]);
		if(item == NULL)
		{
			return;
		}

		file_path = item->file_path;

		// 検索失敗
		if(file_path == NULL)
		{
			return;
		}
		else
		{
			int index = GetCanvasIndex((APPLICATION*)plug_in->application,
				file_path);
			if(index >= 0)
			{
				gtk_notebook_set_current_page(GTK_NOTEBOOK(((APPLICATION*)(plug_in->application))->widgets->note_book), index);
			}
			else
			{
				DRAW_WINDOW *active;
				OpenImageFile(file_path, (APPLICATION*)plug_in->application);
				active = GetActiveDrawWindow((APPLICATION*)plug_in->application);
				if(active != NULL)
				{
					gtk_widget_show_all(active->window);
				}
			}
		}
	}
}

/*
* GetDirectoryContents関数
* サブディレクトリ含むディレクトリ内の画像サムネイルの情報を取得
* 引数  
* plug_in			: プラグインを管理する構造体
* icon_view			: サムネイル一覧表示ウィジェット
* directory_path	: チェックするディレクトリのパス
* icon_size			: サムネイルの最大サイズ
*/
void GetDirectoryContents(PLUG_IN_DATA* plug_in, GtkWidget* icon_view, const char* directory_path, int icon_size)
{
	// ディレクトリとして扱ってみる
	GDir *dir = g_dir_open(directory_path, 0, NULL);
	GDir *sub_dir;
	// ファイル名
	const gchar *file_name;
	// ファイルパス
	char file_path[4096];

	if(dir == NULL)
	{
		return;
	}

	// ディレクトリ内全てのアイテムをチェック
	while((file_name = g_dir_read_name(dir)) != NULL)
	{	// サブディレクトリとして扱ってみる
		(void)sprintf(file_path, "%s/%s", directory_path, file_name);
		sub_dir = g_dir_open(file_path, 0, NULL);
		if(sub_dir != NULL)
		{	// ディレクトリだった
			g_dir_close(sub_dir);
			GetDirectoryContents(plug_in, icon_view, file_path, icon_size);
		}
		else
		{	// ディレクトリじゃなかった
				// サムネイルを追加
			(void)AppendFileItem(icon_view, file_path, icon_size);
		}
	}	// ディレクトリ内全てのアイテムをチェック
		// while((file_name = g_dir_read_name(dir)) != NULL)
}

static int CompareFileChangeTime(const char* file_path1, const char* file_path2)
{
	GFile *file1, *file2;
	GFileInfo *info1, *info2;
	uint64 file1_changed_time, file2_changed_time;

	file1 = g_file_new_for_path(file_path1);
	file2 = g_file_new_for_path(file_path2);

	info1 = g_file_query_info(file1, G_FILE_ATTRIBUTE_TIME_CHANGED, G_FILE_QUERY_INFO_NONE, NULL, NULL);
	info2 = g_file_query_info(file2, G_FILE_ATTRIBUTE_TIME_CHANGED, G_FILE_QUERY_INFO_NONE, NULL, NULL);

	file1_changed_time = g_file_info_get_attribute_uint64(info1, G_FILE_ATTRIBUTE_TIME_CHANGED);
	file2_changed_time = g_file_info_get_attribute_uint64(info2, G_FILE_ATTRIBUTE_TIME_CHANGED);

	g_object_unref(info2);
	g_object_unref(info1);

	g_object_unref(file2);
	g_object_unref(file1);

	return file1_changed_time == file2_changed_time;
}

static int CheckTargetDirectoryUpdate(const char* directory_path, GList* before_check_list)
{
	GDir *directory = g_dir_open(directory_path, 0, NULL);
	GDir *sub_directory;
	GList *list;
	const char *file_name;
	char file_path[4096];

	if(directory == NULL)
	{
		return FALSE;
	}

	// ディレクトリ内全てのアイテムをチェック
	while((file_name = g_dir_read_name(directory)) != NULL)
	{	// サブディレクトリとして扱ってみる
		(void)sprintf(file_path, "%s/%s", directory_path, file_name);
		sub_directory = g_dir_open(file_path, 0, NULL);
		if(sub_directory != NULL)
		{	// ディレクトリだった
			g_dir_close(sub_directory);
			if(CheckTargetDirectoryUpdate(file_path, before_check_list))
			{
				return TRUE;
			}
		}
		else
		{
			// リストのアイテムと比較
			list = before_check_list;
			while(list != NULL)
			{
				if(strcmp(file_path, ((FILE_ITEM*)list->data)->file_path) == 0)
				{
					if(CompareFileChangeTime(file_path, ((FILE_ITEM*)list->data)->file_path) == FALSE)
					{
						return TRUE;
					}
				}
				list = list->next;
			}
		}
	}

	return FALSE;
}

/*
 CheckDirectoryUpdate関数
 フォルダ内容が更新されたか、確認する
 引数
 plug_in	: プラグインを管理する構造体
 返り値
	更新有：TRUE、無：FALSE
*/
int CheckDirectoryUpdate(PLUG_IN_DATA* plug_in)
{
	GList *before_check_list;

	before_check_list = (GList*)g_object_get_data(G_OBJECT(plug_in->file_view), "path_list");

	return CheckTargetDirectoryUpdate(plug_in->directory_path, before_check_list);
}

/*
 IconSizeComboBoxChanged関数
 アイコンサイズが変更された時のコールバック関数
 引数
 combo_box	: アイコンサイズ変更用ウィジェット
 plug_in	: プラグインを管理する構造体
*/
static void IconSizeComboBoxChanged(GtkWidget* combo_box, PLUG_IN_DATA* plug_in)
{
	int index = gtk_combo_box_get_active(GTK_COMBO_BOX(combo_box));

	if(index >= 0)
	{
		GtkListStore *store;
		plug_in->icon_size = g_icon_sizes[index];

		store = GTK_LIST_STORE(gtk_icon_view_get_model(GTK_ICON_VIEW(plug_in->file_view)));
		if(store != NULL)
		{
			gtk_list_store_clear(store);
			GetDirectoryContents(plug_in, plug_in->file_view,
				plug_in->directory_path, plug_in->icon_size);
			gtk_widget_show_all(plug_in->file_view);
		}
	}
}

static void PathListFree(void* target, void* dummy)
{
	if(target != NULL)
	{
		g_free(((FILE_ITEM*)target)->file_path);
		MemoryFree(target);
	}
}

/*
 DirectoryChooserChanged関数
 ディレクトリ選択が変更された時のコールバック関数
 引数
 button		: ディレクトリ選択用のボタンウィジェットウィジェット
 plug_in	: プラグインを管理する構造体
*/
static void DirectoryChooserChanged(GtkFileChooserButton* button, PLUG_IN_DATA* plug_in)
{
	char *path;

	path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(button));

	if(path != NULL)
	{
		GList *path_list = (GList*)g_object_get_data(G_OBJECT(plug_in->file_view), "path_list");
		g_list_foreach(path_list, (GFunc)PathListFree, NULL);
		path_list = g_list_alloc();
		g_object_set_data(G_OBJECT(plug_in->file_view), "path_list", path_list);
		g_free(plug_in->directory_path);
		plug_in->directory_path = g_strdup(path);
		gtk_list_store_clear(GTK_LIST_STORE(
			gtk_icon_view_get_model(GTK_ICON_VIEW(plug_in->file_view))));
		GetDirectoryContents(plug_in, plug_in->file_view,
				plug_in->directory_path, plug_in->icon_size);
		gtk_widget_show_all(plug_in->file_view);
	}
}

static gboolean TimerCallback(PLUG_IN_DATA* plug_in)
{
	if(plug_in->directory_path != NULL)
	{
		if(CheckDirectoryUpdate(plug_in))
		{
			GList *path_list = (GList*)g_object_get_data(G_OBJECT(plug_in->file_view), "path_list");
			g_list_foreach(path_list, (GFunc)PathListFree, NULL);
			path_list = g_list_alloc();
			g_object_set_data(G_OBJECT(plug_in->file_view), "path_list", path_list);
			gtk_list_store_clear(GTK_LIST_STORE(
				gtk_icon_view_get_model(GTK_ICON_VIEW(plug_in->file_view))));
			GetDirectoryContents(plug_in, plug_in->file_view,
					plug_in->directory_path, plug_in->icon_size);
			gtk_widget_show_all(plug_in->file_view);
		}
	}

	return TRUE;
}

/*
 FileViewWidgetNew関数
 ファイル選択用のウィジェットを作成する
 引数
 plug_in_data	: プラグインを管理するデータ
 directory		: 最初に表示するディレクトリ
 icon_size		: サムネイルのサイズ
 返り値
	作成したウィジェットのデータ
*/
GtkWidget* FileViewWidgetNew(void* plug_in_data, const char* directory, int icon_size)
{
	PLUG_IN_DATA *plug_in = (PLUG_IN_DATA*)plug_in_data;
	GtkWidget *main_box;
	// 対象フォルダー選択用
	GtkWidget *directory_chooser_box;
	GtkWidget *directory_chooser_button;
	GtkWidget *label;
	int size_index = -1;
	int i;

	main_box = gtk_vbox_new(FALSE, 0);
	
	// フォルダー選択用ウィジェット作成
	label = gtk_label_new("Choose Folder");
	directory_chooser_box = gtk_hbox_new(FALSE, 0);
	directory_chooser_button = gtk_file_chooser_button_new("Select Pictures Folder", GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
	gtk_box_pack_start(GTK_BOX(directory_chooser_box), label, FALSE, FALSE, 0);
	(void)g_signal_connect(G_OBJECT(directory_chooser_button), "file-set", G_CALLBACK(DirectoryChooserChanged), plug_in);
	gtk_box_pack_start(GTK_BOX(directory_chooser_box), directory_chooser_button, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(main_box), directory_chooser_box, FALSE, FALSE, 0);

	if(icon_size > 0)
	{
		for(i=0; i<sizeof(g_icon_sizes)/sizeof(g_icon_sizes[0]); i++)
		{
			if(icon_size == g_icon_sizes[i])
			{
				size_index = i;
				plug_in->icon_size = icon_size;
			}
		}
	}

	if(plug_in->icon_size <= 0)
	{
		plug_in->icon_size = g_icon_sizes[0];
	}

	{
		GtkWidget *chooser_button;

		chooser_button = gtk_file_chooser_button_new("Folder",
			GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(chooser_button),
			 directory);
	}

	{
		GtkWidget *hbox;
		GtkWidget *combo_box;
		GtkWidget *label;

		label = gtk_label_new("ICON SIZE : ");
#if GTK_MAJOR_VERSION <= 2
		combo_box = gtk_combo_box_new_text();
#else
		combo_box = gtk_combo_box_text_new();
#endif
		for(i=0; i<sizeof(g_icon_sizes) / sizeof(g_icon_sizes[0]); i++)
		{
#if GTK_MAJOR_VERSION <= 2
			gtk_combo_box_append_text(GTK_COMBO_BOX(combo_box), g_icon_size_text[i]);
#else
			gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_box), g_icon_size_text[i]);
#endif
		}
		if(size_index >= 0)
		{
			gtk_combo_box_set_active(GTK_COMBO_BOX(combo_box), size_index);
		}
		(void)g_signal_connect(G_OBJECT(combo_box), "changed",
			G_CALLBACK(IconSizeComboBoxChanged), plug_in);

		hbox = gtk_hbox_new(FALSE, 0);
		gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);
		gtk_box_pack_start(GTK_BOX(hbox), combo_box, FALSE, FALSE, 0);
		gtk_box_pack_start(GTK_BOX(main_box), hbox, FALSE, FALSE, 0);
	}

	{
		GtkWidget *scrolled_window;
		GtkWidget *icon_view;
		GtkListStore *store;
		GList *path_list;

		scrolled_window = gtk_scrolled_window_new(NULL, NULL);
		gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_window),
			GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
		store = gtk_list_store_new(NUM_FILE_VIEW_COLUMN_ID,
			GDK_TYPE_PIXBUF, G_TYPE_STRING);
		icon_view = gtk_icon_view_new_with_model(GTK_TREE_MODEL(store));
		gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(scrolled_window), icon_view);
		g_object_unref(store);

		plug_in->file_view = icon_view;

		gtk_icon_view_set_columns(GTK_ICON_VIEW(icon_view), 2);
		gtk_icon_view_set_item_width(GTK_ICON_VIEW(icon_view), -1);

		path_list = g_list_alloc();
		g_object_set_data(G_OBJECT(icon_view), "path_list", path_list);

		gtk_icon_view_set_pixbuf_column(GTK_ICON_VIEW(icon_view),
			FILE_VIEW_COLUMN_ID_ICON);
		gtk_icon_view_set_text_column(GTK_ICON_VIEW(icon_view),
			FILE_VIEW_COLUMN_ID_NAME);
		(void)g_signal_connect(G_OBJECT(icon_view),
			"item-activated", G_CALLBACK(FileViewDoubleClicked), plug_in);
		gtk_icon_view_set_item_width(GTK_ICON_VIEW(icon_view), plug_in->icon_size);

		gtk_box_pack_start(GTK_BOX(main_box), scrolled_window, TRUE, TRUE, 0);

		if(directory != NULL)
		{
			plug_in->directory_path = g_strdup(directory);
			GetDirectoryContents(plug_in, icon_view, directory, plug_in->icon_size);
		}
	}

	// plug_in->timer_id = g_timeout_add_full(G_PRIORITY_DEFAULT_IDLE, 1000 * 60, (GSourceFunc)TimerCallBack, plug_in, NULL);

	return main_box;
}
