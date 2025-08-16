// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <errno.h>

#include "../../ini_file.h"
#include "../../gui/GTK/gtk_widgets.h"
#include "plug_in.h"
#include "file_view.h"
#include "menu.h"
#include "utils.h"
#include "label.h"
#include "memory.h"

// ドラッグ&ドロップの判定用
#define DROP_URI 10

#define INITIALIZE_FILE_PATH "plug-in/file_view.ini"

/*
* ReadInitializeFile関数
* プラグインの初期化データを読み込む
* 引数
* plug_in		: アプリケーションを管理する構造体
* initialize	: 初期化用データ
* file_path		: データファイルのパス
*/
void ReadInitializePlugInFile(
	PLUG_IN_DATA* plug_in,
	INITIALIZE_PLUG_IN_DATA* initialize,
	const char *file_path
)
{
	// 初期化データ読み込み用
	INI_FILE *file;
	// ファイルへのポインタ
	FILE *fp;
	// ファイルのバイト数
	size_t data_size;

	// ファイルオープン
	fp = fopen(file_path, "rb");
	if(fp == NULL)
	{
		return;
	}

	// ファイルのバイト数を取得
	(void)fseek(fp, 0, SEEK_END);
	data_size = ftell(fp);
	rewind(fp);

	// 読み込み用データを作成
	file = CreateIniFile((void*)fp, (size_t (*)(void*, size_t, size_t, void*))fread,
		data_size, INI_READ);

	// ウィンドウの位置とサイズを読み込む
	initialize->window_x = IniFileGetInteger(file, "MAIN_WINDOW", "X");
	initialize->window_y = IniFileGetInteger(file, "MAIN_WINDOW", "Y");
	initialize->window_width = IniFileGetInteger(file, "MAIN_WINDOW", "WIDTH");
	initialize->window_height = IniFileGetInteger(file, "MAIN_WINDOW", "HEIGHT");

	// 初期のディレクトリのパスを読み込む
	plug_in->directory_path = IniFileStrdup(file, "DEFAULT_DIRECTORY", "PATH");

	// サムネイルのサイズを読み込む
	plug_in->icon_size = IniFileGetInteger(file, "ICON_SIZE", "SIZE");

	// メモリ開放
	(void)fclose(fp);
	file->delete_func(file);
}

/*
* WriteInitialize関数
* アプリケーションの初期化データを書き込む
* 引数
* plug_in	: プラグインを管理する構造体
* file_path	: データファイルのパス
*/
void WriteInitialize(PLUG_IN_DATA* plug_in, const char *file_path)
{
	// 初期化データ書き込み用
	INI_FILE *file;
	// ファイルへのポインタ
	FILE* fp;

	// ファイルオープン
	fp = fopen(file_path, "wb");
	if(fp == NULL)
	{
		return;
	}

	// 書き込み用データを作成
	file = CreateIniFile((void*)fp, NULL, 0, INI_WRITE);

	// メインウィンドウの座標とサイズを書き込む
	{
		gint x, y;
		gint width, height;

		gtk_window_get_position(GTK_WINDOW(plug_in->window), &x, &y);
		gtk_window_get_size(GTK_WINDOW(plug_in->window), &width, &height);

		(void)IniFileAddInteger(file, "MAIN_WINDOW", "X", x, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "Y", y, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "WIDTH", width, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "HEIGHT", height, 10);
	}

	// 最初にチェックするディレクトリのパスを書き込む
	(void)IniFileAddString(file, "DEFAULT_DIRECTORY", "PATH", plug_in->directory_path);

	// サムネイルのサイズを書き込む
	(void)IniFileAddInteger(file, "ICON_SIZE", "SIZE", plug_in->icon_size, 10);

	// 作成したデータをファイルに書き込む
	(void)WriteIniFile(file, (size_t (*)(void*, size_t, size_t, void*))fwrite);

	file->delete_func(file);
	(void)fclose(fp);
}

/*
* OnDeleteMainWindow関数
* メインウィンドウが閉じられる前に呼び出される
* 引数
* window		: メインウィンドウウィジェット
* event_info	: ウィンドウを閉じるイベントの情報
* plug_in		: プラグインを管理する構造体
* 返り値
*	そのままウィンドウを閉じる:FALSE	ウィンドウを閉じない:TRUE
*/
static gboolean OnDeleteMainWindow(GtkWidget* window, GdkEvent* event_info, PLUG_IN_DATA* plug_in)
{
	// 初期化データを書き出す
	WriteInitialize(plug_in, INITIALIZE_FILE_PATH);

	return FALSE;
}

/*
* DragDataRecieveCallBack関数
* ドラッグ&ドロップされた時に呼び出される
* 引数
* widget			: ドラッグ&ドロップされたウィジェット
* conext			: ドラッグ&ドロップ処理のコンテキスト
* x					: ドロップされた時のマウスのX座標
* y					: ドロップされた時のマウスのY座標
* selection_data	: ファイルパスが入っている
* target_type		: ドロップされたデータのタイプ
* time_stamp		: ドロップイベントの発生した時間
* plug_in			: プラグインを管理する構造体
*/
static void DragDataRecieveCallBack(
	GtkWidget* widget,
	GdkDragContext* context,
	gint x,
	gint y,
	GtkSelectionData* selection_data,
	guint target_type,
	guint time_stamp,
	PLUG_IN_DATA* plug_in
)
{
	// ドロップされたデータの整合性を確認
	if((selection_data != NULL) && (gtk_selection_data_get_length(selection_data) >= 0))
	{	// ドロップされたデータはファイルパス
		if(target_type == DROP_URI)
		{
			// ディレクトリオープン用
			GDir *dir;
			// ドロップされたデータからURIの形式で取り出す
			gchar **uris;
			gchar **uri;
			// UTF-8のパス
			gchar *file_path;
			// '\'を'/'へ変換用
			gchar *str;

			gdk_threads_enter();

			// URI形式を一つ一つのURIに変換
			uris = g_uri_list_extract_uris(selection_data->data);
			// それぞれのURIをUTF-8→OSの文字コードに変換して
				// ファイルをオープン、メタデータを取得
			for(uri = uris; *uri != NULL; uri++)
			{
				file_path = g_filename_from_uri(*uri, NULL, NULL);
				// '\'を'/'へ変換
				str = file_path;
				while(*str != '\0')
				{
					if(*str == '\\')
					{
						*str = '/';
					}

					str = g_utf8_next_char(str);
				}

				// ディレクトリオープン
				dir = g_dir_open(file_path, 0, NULL);
				// オープンに失敗したらファイルオープンを試す
				if(dir != NULL)
				{	// 成功したのでディレクトリ内の全てのアイテムをチェック
					gtk_list_store_clear(GTK_LIST_STORE(
						gtk_icon_view_get_model(GTK_ICON_VIEW(plug_in->file_view))));
					GetDirectoryContents(plug_in, plug_in->file_view, file_path, plug_in->icon_size);
				}

				g_free(file_path);
			}

			g_strfreev(uris);

			gdk_threads_leave();
		}

		// ドラッグ&ドロップのデータを削除
		gtk_drag_finish(context, TRUE, TRUE, time_stamp);
	}
}

/*
* Initialize関数
* プラグインの初期化処理
* 引数
* plug_in	: プラグインを管理する構造体
* app		: アプリケーションを管理する構造体
* label		: UIのラベル文字列データ
*/
void Initialize(PLUG_IN_DATA* plug_in, APPLICATION* app, FILE_VIEW_LABEL* label)
{
#define BUTTON_IMAGE_SIZE 32
	// 初期化データ
	INITIALIZE_PLUG_IN_DATA initialize = {0};
	// ファイルドロップ対応用
	GtkTargetEntry target_list[] = {{"text/uri-list", 0, DROP_URI}};
	// 絶対パス作成用(Mac対策)
	char *file_path;
	char *current_path;
	// ファイル選択ウィジェット
	GtkWidget *main_box;

	plug_in->application = (void*)app;
	plug_in->label = label;

	// 初期化データを読み込む
	current_path = g_get_current_dir();
	file_path = g_build_filename(current_path, INITIALIZE_FILE_PATH, NULL);
	ReadInitializePlugInFile(plug_in, &initialize, file_path);
	g_free(file_path);

	// ラベルデータを読み込む
	LoadPlugInLabel(label, "./plug-in/lang/japanese.lang");

	// メインウィンドウを作成
	plug_in->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	// ウィンドウの座標を設定
	gtk_window_move(GTK_WINDOW(plug_in->window), initialize.window_x, initialize.window_y);
	// ウィンドウのサイズを設定
	gtk_widget_set_size_request(plug_in->window, initialize.window_width, initialize.window_height);

	// メインウィンドウが閉じる時のイベントを記述
	(void)g_signal_connect(G_OBJECT(plug_in->window), "delete-event",
		G_CALLBACK(OnDeleteMainWindow), plug_in);

	// ファイルのドロップを設定
	gtk_drag_dest_set(
		plug_in->window,
		GTK_DEST_DEFAULT_ALL,
		target_list,
		1,
		GDK_ACTION_COPY
	);
	gtk_drag_dest_add_uri_targets(plug_in->window);
	(void)g_signal_connect(G_OBJECT(plug_in->window), "drag-data-received",
		G_CALLBACK(DragDataRecieveCallBack), plug_in);

	// ファイルリストビューを登録
	main_box = FileViewWidgetNew((void*)plug_in, plug_in->directory_path,
		plug_in->icon_size);
	gtk_container_add(GTK_CONTAINER(plug_in->window), main_box);

	// メインウィンドウを表示
	gtk_widget_show_all(plug_in->window);

	g_free(current_path);
}

int main(void)
{
	return 0;
}
