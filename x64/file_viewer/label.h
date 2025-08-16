#ifndef _INCLUDED_LABEL_H_
#define _INCLUDED_LABEL_H_

typedef struct _FILE_VIEW_LABEL
{
	struct
	{
		char *file, *open, *dir_open;
	} menu;
} FILE_VIEW_LABEL;

/*
* LoadPlugInLabel関数
* プラグインで使うラベルの文字データを読み込む
* label				: ラベルの文字データを記憶する構造体
* land_file_path	: 文字データの入ったファイルのパス
*/
extern void LoadPlugInLabel(FILE_VIEW_LABEL* label, const char* lang_file_path);

#endif	// #ifndef _INCLUDED_LABEL_H_
