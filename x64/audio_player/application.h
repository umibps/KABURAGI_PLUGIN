#ifndef _INCLUDED_APPLICATION_H_
#define _INCLUDED_APPLICATION_H_

#include <gtk/gtk.h>
#include "audio_player.h"
#include "file_list_view.h"
#include "label.h"

typedef enum _eAPPLICATION_FLAGS
{
	APPLICATION_FLAG_PAUSE = 0x01,				// 一時停止中のフラグ
	APPLICATION_FLAG_IN_PLAY_CONTROL = 0x02,
	APPLICATION_FLAG_SHUFFLE_PLAY = 0x04		// ランダム再生のフラグ
} eAPPLICATION_FLAGS;

// 再生終了後の挙動
typedef enum _eAUDIO_PLAYER_PLAY_MODE
{
	APPLICATION_PLAYER_STOP_AT_END,			// 1曲再生終了したら停止
	APPLICATION_PLAYER_ONE_LOOP,			// 1曲ループ再生
	APPLICATION_PLAYER_STOP_AT_LIST_END,	// リスト終了まで再生
	APPLICATION_PLAYER_LIST_LOOP			// リストをループ再生
} eAUDIO_PLAYER_PLAY_MODE;

typedef struct _APPLICATION_INITIALIZE
{
	// メインウィンドウの座標
	int window_x, window_y;
	// メインウィンドウのサイズ
	int window_width, window_height;
} APPLICATION_INITIALIZE;

typedef struct _APPLICATION
{
	// 音声再生用のデータ
	struct
	{
		// 音声再生のデータ
		AUDIO_PLAYER *audio_player;
		// ファイルへのポインタ
		FILE *fp;
		// ファイルの絶対パス
		char *file_path;
		// 音声再生時のボリューム
		FLOAT_T volume;
		// 現在再生中の音声データのパス
		SOUND_PROPERTY *current_play;
		// 再生終了後の挙動
		eAUDIO_PLAYER_PLAY_MODE play_mode;
		// ランダム再生時の再生順序
		int *random_order;
		// ランダム再生時の再生位置
		int random_position;
	} play_data;

	// GUIのデータ群
	struct
	{
		// メインウィンドウ
		GtkWidget *window;
		// 再生ボタン
		GtkWidget *play_button;
		// 一時停止ボタン
		GtkWidget *pause_button;
		// プレイモード設定ボタンの画像
		GtkWidget *play_mode_image;
		// ボリュームコントロール
		GtkWidget *volume_control;
		// ファイルリストのスクロール
		GtkWidget *scrolled_window;
		// ファイルリスト
		GtkWidget *list_view;
		// 時限で呼び出される関数のID
		gulong time_oud_id;
	} widgets;

	// ファイルリスト
	FILE_LIST file_list;

	// GUIに表示する文字列
	LABEL *label;

	unsigned int flags;
} APPLICATION;

// 関数のプロトタイプ宣言
/*
* ReadInitializeFile関数
* アプリケーションの初期化データを読み込む
* 引数
* app			: アプリケーションを管理する構造体
* initialize	: 初期化用データ
* file_path		: データファイルのパス
*/
extern void ReadInitializeFile(
	APPLICATION* app,
	APPLICATION_INITIALIZE* initialize,
	const char *file_path
);

/*
* WriteInitialize関数
* アプリケーションの初期化データを書き込む
* 引数
* app		: アプリケーションを管理する構造体
* file_path	: データファイルのパス
*/
extern void WriteInitialize(APPLICATION* app, const char *file_path);

/*
* TimeOutCallBack関数
* 引数
* app	: アプリケーションを管理する構造体
* 返り値
*	常にTRUE
*/
extern gboolean TimeOutCallBack(APPLICATION* app);

/*
* MenuBarNew関数
* メニューバーを作成する
* 引数
* label	: アプリケーションで使用するラベルの文字列データ
* app	: アプリケーションを管理する構造体
* 返り値
*	メニューバーウィジェット
*/
extern GtkWidget* MenuBarNew(LABEL* label, APPLICATION* app);

/*
* ExecuteFileOpen関数
* 「ファイルを開く」を実行
* 引数
* app	: アプリケーションを管理する構造体
*/
extern void ExecuteFileOpen(APPLICATION* app);

/*
* ModelInitialize関数
* リストビューの表示初期化
* tree_view	: リストビューウィジェット
* label		: 表示する文字列
*/
extern void ModelInitialize(GtkWidget* tree_view, LABEL* label);


/*
* ListAppendSoundData関数
* 音声データの情報をリストに追加する
* 引数
* app			: アプリケーションを管理する構造体
* property_data	: 音声のメタデータ
*/
extern void ListAppendSoundData(APPLICATION* app, SOUND_PROPERTY* property_data);

/*
* ListViewDoubleClicked関数
* 音声ファイルリストがダブルクリックされた時に呼び出される
* 引数
* tree_view	: リストビューウィジェット
* path		: アクティブなパス
* column	: アクティブな列
* app		: アプリケーションを管理する構造体
*/
extern void ListViewDoubleClicked(
	GtkWidget* tree_view,
	GtkTreePath* path,
	GtkTreeViewColumn* column,
	APPLICATION* app
);

/*
* GetDirectoryContents関数
* サブディレクトリ含むディレクトリ内の音声データの情報を取得
* 引数
* app				: アプリケーションを管理する構造体
* directory_path	: チェックするディレクトリのパス
*/
extern void GetDirectoryContents(APPLICATION* app, const char* directory_path);

/*
* ResetRandomOrder関数
* ランダム再生の順序をリセット
* 引数
* app	: アプリケーションを管理する構造体
*/
extern void ResetRandomOrder(APPLICATION* app);

#endif	// #ifndef _INCLUDED_APPLICATION_H_
