#ifndef _INCLUDED_FILE_VIEW_PLUG_IN_H_
#define _INCLUDED_FILE_VIEW_PLUG_IN_H_

#include <gtk/gtk.h>

#include "label.h"

typedef struct _INITIALIZE_PLUG_IN_DATA
{
	int window_x, window_y;
	int window_width, window_height;
} INITIALIZE_PLUG_IN_DATA;

typedef struct _PLUG_IN_DATA
{
	GtkWidget *file_view;
	GtkWidget *window;
	char *directory_path;
	void *application;
	int icon_size;
	FILE_VIEW_LABEL *label;
} PLUG_IN_DATA;

/*
* GetDirectoryContents関数
* サブディレクトリ含むディレクトリ内の画像サムネイルの情報を取得
* 引数
* plug_in			: プラグインを管理する構造体
* icon_view			: サムネイル一覧表示ウィジェット
* directory_path	: チェックするディレクトリのパス
* icon_size			: サムネイルの最大サイズ
*/
void GetDirectoryContents(PLUG_IN_DATA* plug_in, GtkWidget* icon_view, const char* directory_path, int icon_size);

#endif	// #ifndef _INCLUDED_FILE_VIEW_PLUG_IN_H_
