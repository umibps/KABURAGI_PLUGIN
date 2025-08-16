#ifndef _INCLUDED_FILE_LIST_VIEW_H_
#define _INCLUDED_FILE_LIST_VIEW_H_

#include <gtk/gtk.h>

typedef struct _SOUND_PROPERTY
{
	// 曲名
	char *title;
	// アーティスト名
	char *artist;
	// アルバム名
	char *album;
	// 再生時間
	int duration;
	// ファイルパス
	const char *path;
	// リスト用のポインタ
	struct _SOUND_PROPERTY *prev, *next;
} SOUND_PROPERTY;

typedef struct _FILE_LIST
{
	SOUND_PROPERTY *top;
} FILE_LIST;

/*
* AppendSoundPropertyData関数
* 音声データのプロパティを追加
* 引数
* tree_view		: リストビューウィジェット
* property_data	: 追加するデータ
*/
extern void AppendSoundPropertyData(GtkWidget* tree_view, SOUND_PROPERTY* property_data);

/*
* Shuffle関数
* 配列をランダムな順序にする
* 引数
* target	: ランダム化する配列
* size		: 配列のサイズ
* start		: 開始要素(開始もランダムにしたい場合は-1)
*/
extern void Shuffle(int* target, int size, int start);

#endif	// #ifndef _INCLUDED_FILE_LIST_VIEW_H_
