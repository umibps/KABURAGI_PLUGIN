// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include "application.h"
#include "memory.h"
#include "ini_file.h"

/*
* ReadInitializeFile関数
* アプリケーションの初期化データを読み込む
* 引数
* app			: アプリケーションを管理する構造体
* initialize	: 初期化用データ
* file_path		: データファイルのパス
*/
void ReadInitializeFile(
	APPLICATION* app,
	APPLICATION_INITIALIZE* initialize,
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
	initialize->window_x = IniFileGetInt(file, "MAIN_WINDOW", "X");
	initialize->window_y = IniFileGetInt(file, "MAIN_WINDOW", "Y");
	initialize->window_width = IniFileGetInt(file, "MAIN_WINDOW", "WIDTH");
	initialize->window_height = IniFileGetInt(file, "MAIN_WINDOW", "HEIGHT");

	// 音量データを読み込む
	app->play_data.volume = IniFileGetDouble(file, "PLAYER", "VOLUME");

	// ランダム再生のON/OFFを読み込む
	if(IniFileGetInt(file, "PLAYER", "SHUFFLE") != 0)
	{
		app->flags |= APPLICATION_FLAG_SHUFFLE_PLAY;
	}

	// メモリ開放
	(void)fclose(fp);
	file->delete_func(file);
}

/*
* WriteInitialize関数
* アプリケーションの初期化データを書き込む
* 引数
* app		: アプリケーションを管理する構造体
* file_path	: データファイルのパス
*/
void WriteInitialize(APPLICATION* app, const char *file_path)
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

		gtk_window_get_position(GTK_WINDOW(app->widgets.window), &x, &y);
		gtk_window_get_size(GTK_WINDOW(app->widgets.window), &width, &height);

		(void)IniFileAddInteger(file, "MAIN_WINDOW", "X", x, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "Y", y, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "WIDTH", width, 10);
		(void)IniFileAddInteger(file, "MAIN_WINDOW", "HEIGHT", height, 10);
	}

	// ボリュームを書き込む
	(void)IniFileAddDouble(file, "PLAYER", "VOLUME", app->play_data.volume);

	// ランダム再生のON/OFFを書き込む
	(void)IniFileAddInteger(file, "PLAYER", "SHUFFLE",
		((app->flags & APPLICATION_FLAG_SHUFFLE_PLAY) != 0) ? 1 : 0, 10);

	// 作成したデータをファイルに書き込む
	(void)WriteIniFile(file, (size_t (*)(void*, size_t, size_t, void*))fwrite);

	file->delete_func(file);
	(void)fclose(fp);
}

/*
* TimeOutCallBack関数
* 引数
* app	: アプリケーションを管理する構造体
* 返り値
*	常にTRUE
*/
gboolean TimeOutCallBack(APPLICATION* app)
{
	// 再生中のデータがあれば
	if(app->play_data.audio_player != NULL
		&& (app->flags & APPLICATION_FLAG_PAUSE) == 0)
	{	// 一時停止中でなければ再生継続
		if(AudioPlayerPlaySound(app->play_data.audio_player) != 0)
		{	// 再生終了

			// 次に再生するデータ
			SOUND_PROPERTY *next;

			// データを開放
			AudioPlayerDestroy(&app->play_data.audio_player);
			MEM_FREE_FUNC(app->play_data.file_path);
			app->play_data.file_path = NULL;

			// モードによって挙動を変更
			switch(app->play_data.play_mode)
			{
			case APPLICATION_PLAYER_STOP_AT_END:
				break;
			case APPLICATION_PLAYER_ONE_LOOP:
				next = app->play_data.current_play;
				app->play_data.file_path = MEM_STRDUP_FUNC(next->path);
				app->play_data.fp = fopen(app->play_data.file_path, "rb");
				app->play_data.audio_player = AudioPlayerNew(
					(void*)app->play_data.fp, (size_t (*)(void*, size_t, size_t, void*))fread,
						(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, NULL, (void (*)(void*))fclose);
				break;
			case APPLICATION_PLAYER_STOP_AT_LIST_END:
				if((app->flags & APPLICATION_FLAG_SHUFFLE_PLAY) == 0)
				{	// ランダム再生OFF
					next = app->play_data.current_play->next;
				}
				else
				{
					int counter = 0;
					int target = app->play_data.random_order[++app->play_data.random_position];

					if(target < 0)
					{
						next = NULL;
					}
					else
					{
						next = app->file_list.top;
						for(counter=0; counter<target-1; counter++)
						{
							next = next->next;
						}
					}
				}

				if(next != NULL)
				{
					app->play_data.file_path = MEM_STRDUP_FUNC(next->path);
					app->play_data.fp = fopen(app->play_data.file_path, "rb");
					app->play_data.audio_player = AudioPlayerNew(
						(void*)app->play_data.fp, (size_t (*)(void*, size_t, size_t, void*))fread,
							(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, NULL, (void (*)(void*))fclose);
					app->play_data.current_play = next;
				}
				else
				{
					app->play_data.current_play = app->file_list.top;
				}

				break;
			case APPLICATION_PLAYER_LIST_LOOP:
				if((app->flags & APPLICATION_FLAG_SHUFFLE_PLAY) == 0)
				{	// ランダム再生OFF
					next = app->play_data.current_play->next;
					if(next == NULL)
					{
						next = app->file_list.top;
					}
				}
				else
				{
					int counter = 0;
					int target = app->play_data.random_order[++app->play_data.random_position];

					if(target < 0)
					{
						ResetRandomOrder(app);
						target = app->play_data.random_order[app->play_data.random_position];
					}

					next = app->file_list.top;
					for(counter=0; counter<target-1; counter++)
					{
						next = next->next;
					}
				}

				app->play_data.file_path = MEM_STRDUP_FUNC(next->path);
				app->play_data.fp = fopen(app->play_data.file_path, "rb");
				app->play_data.audio_player = AudioPlayerNew(
					(void*)app->play_data.fp, (size_t (*)(void*, size_t, size_t, void*))fread,
						(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, NULL, (void (*)(void*))fclose);
				app->play_data.current_play = next;

				break;
			}	// モードによって挙動を変更
				// switch(app->play_data.play_mode)

			if(app->play_data.audio_player != NULL)
			{
				alSourcef(app->play_data.audio_player->source, AL_GAIN, (ALfloat)app->play_data.volume);
			}
		}	// 一時停止中でなければ再生継続
			// if(AudioPlayerPlaySound(app->play_data.audio_player) != 0)
	}	// 再生中のデータがあれば
		// if(app->play_data.audio_player != NULL
			// && (app->flags & APPLICATION_FLAG_PAUSE) == 0)

	return TRUE;
}

/*
* ExecuteFileOpen関数
* 「ファイルを開く」を実行
* 引数
* app	: アプリケーションを管理する構造体
*/
void ExecuteFileOpen(APPLICATION* app)
{
	// ファイル選択のダイアログ
	GtkWidget *chooser;

	chooser = gtk_file_chooser_dialog_new(
		app->label->menu.file_open,
		GTK_WINDOW(app->widgets.window),
		GTK_FILE_CHOOSER_ACTION_OPEN,
		GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
		GTK_STOCK_OPEN, GTK_RESPONSE_OK,
		NULL
	);

	gtk_widget_show_all(chooser);

	// ファイルが選択されたら
	if(gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_OK)
	{
		// メタデータ取得用
		SOUND_PROPERTY *property_data;
		// ファイルパス
		gchar *file_path;
		// システムのパス
		gchar *system_path;

		file_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
		system_path = g_locale_from_utf8(file_path, -1, NULL, NULL, NULL);
		app->play_data.file_path = MEM_STRDUP_FUNC(system_path);
		if(app->play_data.fp != NULL)
		{
			(void)fclose(app->play_data.fp);
		}

		app->play_data.fp = fopen(system_path, "rb");
		if(app->play_data.fp != NULL)
		{
			property_data = (SOUND_PROPERTY*)MEM_ALLOC_FUNC(sizeof(*property_data));
			(void)memset(property_data, 0, sizeof(*property_data));
			app->play_data.audio_player = AudioPlayerNew(
				(void*)app->play_data.fp, (size_t (*)(void*, size_t, size_t, void*))fread,
					(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, property_data, (void (*)(void*))fclose);
			alSourcef(app->play_data.audio_player->source, AL_GAIN, (ALfloat)app->play_data.volume);
			property_data->path = MEM_STRDUP_FUNC(app->play_data.file_path);
			AppendSoundPropertyData(app->widgets.list_view, property_data);
			ListAppendSoundData(app, property_data);
		}

		g_free(file_path);
		g_free(system_path);
	}

	// ダイアログを閉じる
	gtk_widget_destroy(chooser);
}

/*
* ListAppendSoundData関数
* 音声データの情報をリストに追加する
* 引数
* app			: アプリケーションを管理する構造体
* property_data	: 音声のメタデータ
*/
void ListAppendSoundData(APPLICATION* app, SOUND_PROPERTY* property_data)
{
	// まだデータが無い状態ならば先頭に追加
	if(app->file_list.top == NULL)
	{
		app->file_list.top = property_data;
	}
	else
	{
		SOUND_PROPERTY *prev;

		prev = app->file_list.top;
		while(prev->next != NULL)
		{
			prev = prev->next;
		}
		prev->next = property_data;
		property_data->prev = prev;
	}
}

/*
* ResetRandomOrder関数
* ランダム再生の順序をリセット
* 引数
* app	: アプリケーションを管理する構造体
*/
void ResetRandomOrder(APPLICATION* app)
{
	int num_files = gtk_tree_model_iter_n_children(
			gtk_tree_view_get_model(GTK_TREE_VIEW(app->widgets.list_view)), NULL);
	int start = 0;
	app->play_data.random_position = 0;
	app->play_data.random_order = (int*)MEM_REALLOC_FUNC(app->play_data.random_order,
		sizeof(*app->play_data.random_order) * (num_files+1));
	if(app->play_data.file_path != NULL)
	{
		SOUND_PROPERTY *target = app->file_list.top;
		while(target != NULL)
		{
			if(strcmp(app->play_data.file_path, target->path) == 0)
			{
				break;
			}
			start++;
			target = target->next;
		}
		if(start >= num_files)
		{
			start = -1;
		}
	}
	else
	{
		start = -1;
	}

	Shuffle(app->play_data.random_order, num_files, start);
	app->play_data.random_order[num_files] = -1;
}
