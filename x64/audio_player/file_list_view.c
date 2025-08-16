// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <gtk/gtk.h>
#include "application.h"
#include "file_list_view.h"
#include "label.h"
#include "memory.h"

/*
* Shuffle関数
* 配列をランダムな順序にする
* 引数
* target	: ランダム化する配列
* size		: 配列のサイズ
* start		: 開始要素(開始もランダムにしたい場合は-1)
*/
void Shuffle(int* target, int size, int start)
{
	int *rest;				// まだ取り出していない要素
	int remain = size - 1;	// まだ取り出していない要素の数
	int next;				// 次に取り出す要素のインデックス
	int i, j;				// for文用のカウンタ

	// 配列のサイズチェック
	if(size <= 0)
	{
		return;
	}

	// 取り出していない要素配列を作成
	rest = (int*)MEM_ALLOC_FUNC(sizeof(*rest)*size);
	for(i=0; i<size; i++)
	{
		rest[i] = i;
	}

	if(start < 0)
	{	// 初期位置が指定されていないのでランダムに選定
		target[0] = rand() % size;
	}
	else
	{	// 初期位置をセット
		target[0] = start;
	}
	// 最初の要素を未取り出し配列から削除
	for(i=target[0]; i<remain-1; i++)
	{
		rest[i] = rest[i+1];
	}

	for(i=1; remain > 0; i++, remain--)
	{	// 次の値を決定
		next = rand() % remain;
		target[i] = rest[next];
		// 取り出した値を外す
		for(j=next; j<remain-1; j++)
		{
			rest[j] = rest[j+1];
		}
	}

	MEM_FREE_FUNC(rest);
}

/*
* AppendColumn関数
* リストビューに列を追加
* 引数
* tree_view	: リストビューウィジェット
* title		: 列の表題
* order		: 列の番号
*/
static void AppendColumn(GtkWidget* tree_view, const char* title, const int order)
{
	// 列
	GtkTreeViewColumn *column;
	// 表示用データ
	GtkCellRenderer *renderer;

	// 表示用データを作成
	renderer = gtk_cell_renderer_text_new();

	// 列を作成し、レンダラーを追加、モデルとの関連を定義する
	column = gtk_tree_view_column_new_with_attributes(
		title, renderer, "text", order, NULL);
	// 生成した列をリストビューに追加する
	gtk_tree_view_append_column(GTK_TREE_VIEW(tree_view), column);
}

/*
* ModelInitialize関数
* リストビューの表示初期化
* tree_view	: リストビューウィジェット
* label		: 表示する文字列
*/
void ModelInitialize(GtkWidget* tree_view, LABEL* label)
{
	// 列定義用
	GtkListStore *store;

	// 列を定義
	store = gtk_list_store_new(
		4,				// 列の数
		G_TYPE_STRING,	// 曲名
		G_TYPE_STRING,	// アーティスト名
		G_TYPE_STRING,	// アルバム名
		G_TYPE_STRING	// 再生時間
	);

	// ツリービューに登録
	gtk_tree_view_set_model(GTK_TREE_VIEW(tree_view), GTK_TREE_MODEL(store));

	// 一度モデルを開放
	g_object_unref(store);

	AppendColumn(tree_view, label->list_view.title, 0);
	AppendColumn(tree_view, label->list_view.artist, 1);
	AppendColumn(tree_view, label->list_view.album, 2);
	AppendColumn(tree_view, label->list_view.duration, 3);
}

/*
* AppendSoundPropertyData関数
* 音声データのプロパティを追加
* 引数
* tree_view		: リストビューウィジェット
* property_data	: 追加するデータ
*/
void AppendSoundPropertyData(GtkWidget* tree_view, SOUND_PROPERTY* property_data)
{
	// データを追加するリスト
	GtkListStore *store;
	// 追加用のイテレータ
	GtkTreeIter iterator;
	// 再生時間の文字列
	char duration[1024];
	// 時間、分、秒
	int hour, minute, second;

	// 再生時間を文字列化
	hour = property_data->duration / 3600;
	minute = property_data->duration % 3600;
	second = minute % 60;
	minute = minute / 60;
	if(hour > 0)
	{
		(void)sprintf(duration, "%d:%02d:%02d", hour, minute, second);
	}
	else
	{
		(void)sprintf(duration, "%02d:%02d", minute, second);
	}

	// タイトル情報がなければファイル名を設定
	if(property_data->title == NULL && property_data->path != NULL)
	{
		char *str = g_path_get_basename(property_data->path);
		char *name = MEM_STRDUP_FUNC(str);
		g_free(str);
		property_data->title = name;
		str = NULL;
		while(*name != '\0')
		{
			if(*name == '.')
			{
				str = name;
			}
			name++;
		}
		if(str != NULL)
		{
			*str = '\0';
		}
		str = property_data->title;
		name = g_locale_to_utf8(str, -1, NULL, NULL, NULL);
		MEM_FREE_FUNC(str);
		property_data->title = MEM_STRDUP_FUNC(name);
		g_free(name);
	}

	// リストビューからモデルを取得
	store = GTK_LIST_STORE(gtk_tree_view_get_model(GTK_TREE_VIEW(tree_view)));
	// 新たにデータを追加する
	gtk_list_store_append(store, &iterator);
	gtk_list_store_set(store, &iterator,
		0, property_data->title, 1, property_data->artist, 2, property_data->album,
			3, duration, -1);
}

/*
* ListViewDoubleClicked関数
* 音声ファイルリストがダブルクリックされた時に呼び出される
* 引数
* tree_view	: リストビューウィジェット
* path		: アクティブなパス
* column	: アクティブな列
* app		: アプリケーションを管理する構造体
*/
void ListViewDoubleClicked(
	GtkWidget* tree_view,
	GtkTreePath* path,
	GtkTreeViewColumn* column,
	APPLICATION* app
)
{
	// ダブルクリックされたアイテムのインデックス
	gint *indexes;

	// ダブルクリックされたアイテムのインデックスを取得
	indexes = gtk_tree_path_get_indices(path);
	if(indexes != NULL)
	{	// 取得成功したので再生開始処理

		// 再生するファイル検索用
		SOUND_PROPERTY *sound = app->file_list.top;
		// ループ内でのカウンタ
		int count = 0;

		// 取得したインデックスに相当するデータを探す
		while(sound != NULL)
		{
			if(count == indexes[0])
			{
				break;
			}
			else
			{
				sound = sound->next;
			}
			count++;
		}

		// 検索失敗
		if(sound == NULL)
		{
			return;
		}

		// 現在再生中の音声データが無い、または現在再生中の音声データとは別のデータがクリックされた
		if(app->play_data.file_path == NULL || strcmp(app->play_data.file_path, sound->path) != 0)
		{
			// 一時的にローカルでファイルポインタを保持
				// ↑二重にfcloseしないため
			FILE *fp;

			// 現在再生中のデータを破棄
			//MEM_FREE_FUNC(app->play_data.file_path);

			// 選択されたデータを再生開始
			fp = fopen(sound->path, "rb");
			if(fp != NULL)
			{
				// 以前のデータは破棄
				AudioPlayerDestroy(&app->play_data.audio_player);
				// ファイルをオープン
				app->play_data.fp = fp;
				app->play_data.audio_player = AudioPlayerNew(
					(void*)app->play_data.fp, (size_t (*)(void*, size_t, size_t, void*))fread,
						(int (*)(void*, long, int))fseek, (long (*)(void*))ftell, NULL, (void (*)(void*))fclose);
				// 現在再生中のファイルパスを記憶
				app->play_data.file_path = MEM_STRDUP_FUNC(sound->path);

				// ボリュームを設定
				alSourcef(app->play_data.audio_player->source, AL_GAIN, (ALfloat)app->play_data.volume);

				// 再生ボタンの状態をセット
				gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->widgets.play_button), TRUE);
				app->flags |= APPLICATION_FLAG_IN_PLAY_CONTROL;
				gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->widgets.pause_button), FALSE);
				app->flags &= ~(APPLICATION_FLAG_IN_PLAY_CONTROL);

				// 再生中のデータを記憶
				app->play_data.current_play = sound;

				// ランダム再生に対応したモードなら
				if(app->play_data.play_mode == APPLICATION_PLAYER_STOP_AT_LIST_END
					|| app->play_data.play_mode == APPLICATION_PLAYER_LIST_LOOP)
				{	// ランダム再生ONなら
					if((app->flags & APPLICATION_FLAG_SHUFFLE_PLAY) != 0)
					{	// ランダム再生の順序を生成
						ResetRandomOrder(app);
					}
				}
			}
		}
	}
}

/*
* GetDirectoryContents関数
* サブディレクトリ含むディレクトリ内の音声データの情報を取得
* 引数
* app				: アプリケーションを管理する構造体
* directory_path	: チェックするディレクトリのパス
*/
void GetDirectoryContents(APPLICATION* app, const char* directory_path)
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
			GetDirectoryContents(app, file_path);
		}
		else
		{	// ディレクトリじゃなかった
				// ファイルとして扱う
			// OSでの文字コードに直す
			gchar *system_path;
			FILE *fp;
			// 音声データのメタデータ
			SOUND_PROPERTY *meta_data;

			// OSの文字コードに直してからオープン
			system_path = g_locale_from_utf8(file_path, -1, NULL, NULL, NULL);
			fp = fopen(system_path, "rb");

			if(fp != NULL)
			{
				// メタデータを取得
				meta_data = GetSoundMetaData((void*)fp, (size_t (*)(void*, size_t, size_t, void*))fread,
					(int (*)(void*, long, int))fseek, (long (*)(void*))ftell);
				if(meta_data != NULL)
				{
					meta_data->path = MEM_STRDUP_FUNC(system_path);
					AppendSoundPropertyData(app->widgets.list_view, meta_data);
					ListAppendSoundData(app, meta_data);
				}

				(void)fclose(fp);
			}
			g_free(system_path);
		}
	}	// ディレクトリ内全てのアイテムをチェック
		// while((file_name = g_dir_read_name(dir)) != NULL)
}
