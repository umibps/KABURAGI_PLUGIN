#ifndef _INCLUDED_FILE_VIEW_H_
#define _INCLUDED_FILE_VIEW_H_

#include <gtk/gtk.h>
#include "../../application.h"

typedef struct _FILE_ITEM
{
	// ファイルパス
	char *file_path;
	// リスト用のポインタ
	struct _FILE_ITEM *prev, *next;
} FILE_ITEM;

typedef enum _eFILE_VIEW_COLUMN_ID
{
	FILE_VIEW_COLUMN_ID_ICON,
	FILE_VIEW_COLUMN_ID_NAME,
	NUM_FILE_VIEW_COLUMN_ID
} eFILE_VIEW_COLUMN_ID;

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
GtkWidget* FileViewWidgetNew(void* plug_in_data, const char* directory, int icons_size);

#endif	// #ifndef _INCLUDED_FILE_LIST_VIEW_H_
