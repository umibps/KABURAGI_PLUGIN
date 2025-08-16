// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <string.h>
#include <math.h>
#include <errno.h>
#include "memory.h"
#include "audio_player.h"
#include "file_list_view.h"
#include "nmh.h"

/*
* ReadStream関数
* データ読み込み関数
* 引数
* audio_player	: 音声再生用のデータ
* buffer		: データ読み込み先のバッファ
* read_size		: 読み込むバイト数
* 返り値
*	読み込んだバイト数
*/
static int ReadStream(AUDIO_PLAYER* audio_player, uint8_t* buffer, int read_size)
{
	return (int)audio_player->read_func(buffer, 1, read_size, audio_player->stream);
}

/*
* SeekStream関数
* データシーク用の関数
* 引数
* audio_player	: 音声再生用のデータ
* offset		: シークで移動するバイト数
* whence		: 移動開始位置
* 返り値
*	新しいデータ位置
*/
int64_t SeekStream(AUDIO_PLAYER* audio_player, int64_t offset, int whence)
{
	if(whence == AVSEEK_SIZE)
	{
		int64_t data_size;
		long now_position;

		now_position = audio_player->tell_func(audio_player->stream);
		(void)audio_player->seek_func(audio_player->stream, 0, SEEK_END);
		data_size = audio_player->tell_func(audio_player->stream);
		(void)audio_player->seek_func(audio_player->stream, now_position, SEEK_SET);

		return data_size;
	}
	else
	{
		int result;
		result = audio_player->seek_func(audio_player->stream, (long)offset,whence);
		if(result != 0)
		{
			return -1;
		}
	}

	return (int64_t)audio_player->tell_func(audio_player->stream);
}

/*
* AudioPlayerNew関数
* 音声再生用のメモリ確保及び初期化
* 引数
* stream			: 音声データへのポインタ
* read_func			: データ読み込み用の関数ポインタ
* seek_func			: データシーク用の関数ポインタ
* tell_func			: データ位置取得用の関数ポインタ
* meta_data			: メタデータの保存先
* on_destroy_func	: データ破棄時に呼び出される関数ポインタ
* 返り値
*	初期化された構造体のアドレス
*/
AUDIO_PLAYER* AudioPlayerNew(
	void* stream,
	size_t (*read_func)(void* buffer, size_t block_size, size_t block_num, void* src),
	int (*seek_func)(void* stream, long offset, int whence),
	long (*tell_func)(void* stream),
	SOUND_PROPERTY *meta_data,
	void (*on_destroy_func)(void*)
)
{
	// 返り値
	AUDIO_PLAYER *ret;
	// 読み込みデータ作成用
	AVProbeData probe_data = {0};
	// メタデータ読み込み用
	AVDictionaryEntry *tag = NULL;
	// 読み取った1フレーム分のデータサイズと長さ
	int data_size, length;
	// ステレオデータへの変換用
	uint8 *pointers[SWR_CH_MAX] = {NULL};
	// デコードしたサンプル数
	int decoded_samples;
	// 再生終了したフレーム
	int frame_finished = 0;
	// for文用のカウンタ
	int i;

	// メモリの確保
	ret = (AUDIO_PLAYER*)MEM_ALLOC_FUNC(sizeof(*ret));
	// 0で初期化
	(void)memset(ret, 0, sizeof(*ret));

	// データ読み込み関連の初期化
	ret->stream = stream;
	ret->read_func = read_func;
	ret->seek_func = seek_func;
	ret->tell_func = tell_func;

	// データ破棄時に呼び出される関数を設定
	ret->on_destroy_func = on_destroy_func;

	// 再生実行用のデータを初期化
	ret->alc_device = alcOpenDevice(NULL);
	ret->alc_context = alcCreateContext(ret->alc_device, NULL);

	// パケットを初期化し、音声データ取得の準備
	av_init_packet(&ret->packet);
	// 音声データ読み込み用のコンテキストを作成
	ret->read_context = avio_alloc_context(
		// データ読み込み先のバッファ
		ret->buffer,
		// バッファのバイト数
		AUDIO_PLAYER_BUFFER_SIZE + FF_INPUT_BUFFER_PADDING_SIZE,
		// 書き込みフラグはOFF
		0,
		// 読み込み時に使用するデータのアドレス
		ret,
		// 読み込み用関数
		(int (*)(void*, uint8_t*, int))ReadStream,
		// 書き込み用関数(書き込みは行わない)
		NULL,
		// データシーク用関数
		(int64_t (*)(void*, int64_t, int))SeekStream
	);

	// 音声データのフォーマット特定用のコンテキストを作成
	ret->format = avformat_alloc_context();
	// 作成したコンテキストに読み込み用のデータをセット
	ret->format->pb = ret->read_context;
	// カスタムI/Oで読み込み出来るようにデータをセット
	probe_data.buf = ret->buffer;
	(void)seek_func(stream, 0, SEEK_END);
	data_size = tell_func(stream);
	probe_data.buf_size = min(AUDIO_PLAYER_BUFFER_SIZE + FF_INPUT_BUFFER_PADDING_SIZE, data_size);
	(void)seek_func(stream, 0, SEEK_SET);
	probe_data.filename = "";
	(void)read_func(ret->buffer, 1, probe_data.buf_size, stream);
	(void)seek_func(stream, 0, SEEK_SET);
	// 読み込み用コンテキストにセット
	ret->format->iformat = av_probe_input_format(&probe_data, 1);
	// カスタムI/Oをセットしたフラグをセット
	ret->format->flags = AVFMT_FLAG_CUSTOM_IO;

	// 音声データを読み込み、フォーマットを特定する
	if(avformat_open_input(&ret->format, "", ret->format->iformat, NULL) != 0)
	{
		AudioPlayerDestroy(&ret);
		return NULL;
	}

	// 音声データからストリーム情報を取得する
	if(avformat_find_stream_info(ret->format, NULL) != 0)
	{
		AudioPlayerDestroy(&ret);
		return NULL;
	}

	// 音声ストリームを探す
	ret->stream_index = -1;
	for(i=0; i<(int)ret->format->nb_streams; i++)
	{
		if(ret->format->streams[i]->codec->codec_type == AVMEDIA_TYPE_AUDIO)
		{
			ret->stream_index = i;
			break;
		}
	}
	if(ret->stream_index < 0)
	{	// 音声ストリーム無し
		AudioPlayerDestroy(&ret);
		return NULL;
	}

	// メタデータを取得
	if(meta_data != NULL)
	{
		// 再生時間を計算
		FLOAT_T divide;
		char *temp_str = NULL;
		divide = 1.0 / av_q2d(ret->format->streams[ret->stream_index]->time_base);
		meta_data->duration = (int)(ret->format->streams[ret->stream_index]->duration / divide);

		// 全てのタグ情報を取得
		while((tag = av_dict_get(ret->format->metadata, "", tag, AV_DICT_IGNORE_SUFFIX)) != NULL)
		{	// 文字コードを判定して
			if(nmh_is_utf8(tag->value, (int)strlen(tag->value)) < 0)
			{	// UTF-8以外なら文字コード変換
				if(nmh_is_sjis(tag->value, (int)strlen(tag->value)) > 0)
				{	// Shift-JIS
					temp_str = g_convert(tag->value, -1, "SJIS", "UTF-8", NULL, NULL, NULL);
				}
				else
				{	// JIS
					temp_str = g_convert(tag->value, -1, "JIS", "UTF-8", NULL, NULL, NULL);
				}
			}
			if(strcmp("title", tag->key) == 0)
			{	// 曲目タグ
				if(temp_str != NULL)
				{
					meta_data->title = MEM_STRDUP_FUNC(temp_str);
				}
				else if(tag->value != NULL)
				{
					meta_data->title = MEM_STRDUP_FUNC(tag->value);
				}
			}
			else if(strcmp("artist", tag->key) == 0)
			{	// アーティスト名タグ
				if(temp_str != NULL)
				{
					meta_data->artist = MEM_STRDUP_FUNC(temp_str);
				}
				else if(tag->value != NULL)
				{
					meta_data->artist = MEM_STRDUP_FUNC(tag->value);
				}
			}
			else if(strcmp("album", tag->key) == 0)
			{	// アルバム名タグ
				if(temp_str != NULL)
				{
					meta_data->album = MEM_STRDUP_FUNC(temp_str);
				}
				else if(tag->value != NULL)
				{
					meta_data->album = MEM_STRDUP_FUNC(tag->value);
				}
			}

			if(temp_str != NULL)
			{
				g_free(temp_str);
				temp_str = NULL;
			}
			printf("%s:%s\n", tag->key, tag->value);
		}
	}

	// デコーダーのコンテキストをセット
	ret->context = ret->format->streams[ret->stream_index]->codec;
	// デコーダーを探す
	ret->context->codec = avcodec_find_decoder(ret->context->codec_id);
	// デコーダーを開く
	if(avcodec_open2(ret->context, ret->context->codec, NULL) != 0)
	{
		AudioPlayerDestroy(&ret);
		return NULL;
	}
	ret->flags |= AUDIO_PLAYER_OPENED;

	// フレーム取得用メモリを確保
	ret->frame = avcodec_alloc_frame();

	// OpenALのコンテキストを有効にして音声ソースを作成
	alcMakeContextCurrent(ret->alc_context);
	alGenSources(1, &ret->source);

	// サンプリングレートとモノラルorステレオを設定
	ret->sample_rate = ret->context->sample_rate;
	ret->play_format = (ret->context->channels == 1)
		? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;
	
	// 再生用へデータ変換するための準備
	ret->sample_size = av_get_bytes_per_sample(AV_SAMPLE_FMT_S16);
	ret->channels = av_get_channel_layout_nb_channels(
		(ret->context->channels == 1) ? AV_CH_LAYOUT_MONO : AV_CH_LAYOUT_STEREO);
	ret->swr_context = swr_alloc_set_opts(
		NULL,
		(ret->context->channels == 1) ? AV_CH_LAYOUT_MONO : AV_CH_LAYOUT_STEREO,
		AV_SAMPLE_FMT_S16,
		ret->context->sample_rate,
		av_get_default_channel_layout(ret->context->channels),
		ret->context->sample_fmt,
		ret->context->sample_rate,
		0,
		NULL
	);
	ret->decode_buffer = (uint8*)MEM_ALLOC_FUNC(
		2 * ret->context->sample_rate * ret->sample_size);
	(void)memset(ret->decode_buffer, 0, 2 * ret->context->sample_rate * ret->sample_size);
	pointers[0] = ret->decode_buffer;

	if(ret->swr_context == NULL)
	{
		AudioPlayerDestroy(&ret);
		return NULL;
	}
	else if(swr_init(ret->swr_context) != 0)
	{
		AudioPlayerDestroy(&ret);
		return NULL;
	}

	// OpenALのサウンドバッファにデコードしたデータを入れる
	for(i=0; i<AUDIO_PLAYER_PLAY_BUFFER_NUM;)
	{
		// 音声データを1フレーム分読み込む
		while((length = av_read_frame(ret->format, &ret->packet)) >= 0)
		{	// 音声データならデコード処理へ
			if(ret->packet.stream_index == ret->stream_index)
			{
				break;
			}
		}
		if(length < 0)
		{	// データを全て読み込んだら終了
			ret->num_buffer = i;
			break;
		}

		// 取得したフレームのデータ全てを処理
		while(ret->packet.size > 0)
		{
			// デコード処理を実行
			frame_finished = 0;
			length = avcodec_decode_audio4(ret->context, ret->frame, &frame_finished, &ret->packet);

			//if(data_size > 0)
			if(frame_finished != 0)
			{
				// デコード失敗したら終了
				if(length < 0)
				{
					ret->packet.size = 0;
					return ret;
				}

				// ステレオデータにしてOpenALのバッファに入れる
				decoded_samples = swr_convert(ret->swr_context, pointers, ret->sample_rate,
					(const uint8_t **)ret->frame->extended_data, ret->frame->nb_samples);
				// デコードしたデータをOpenALの再生待ち行列に入れる
				alGenBuffers(1, &ret->play_buffer);
				alBufferData(ret->play_buffer, ret->play_format, ret->decode_buffer,
					decoded_samples * 2 * ret->channels, ret->sample_rate);
				alSourceQueueBuffers(ret->source, 1, &ret->play_buffer);

				// バッファに読み込んだのでカウンタを更新
				i++;
			}

			// デコードした分データ位置を進める
			ret->packet.size -= length;
			ret->packet.data += length;
		}	// 取得したフレームのデータ全てを処理
			// while(ret->packet.size > 0)

		// パケットのメモリを開放
		av_free_packet(&ret->packet);
	}	// OpenALのサウンドバッファにデコードしたデータを入れる
		// for(i=0; i<AUDIO_PLAYER_PLAY_BUFFER_NUM; i++)

	if(ret->num_buffer == 0)
	{
		ret->num_buffer = AUDIO_PLAYER_PLAY_BUFFER_NUM - 1;
	}

	return ret;
}

/*
* AudioPlayerDestroy関数
* 音声再生用のメモリ開放処理
* 引数
* audio_player	: 音声再生用のデータへのポインタのアドレス
*/
void AudioPlayerDestroy(AUDIO_PLAYER** audio_player)
{
	if(*audio_player == NULL)
	{
		return;
	}

	if((*audio_player)->on_destroy_func != NULL)
	{
		(*audio_player)->on_destroy_func((*audio_player)->stream);
	}

	// 再生を停止
	alSourceStop((*audio_player)->source);

	// OpenAL(再生実行用)のデータを削除
	alcDestroyContext((*audio_player)->alc_context);
	alcCloseDevice((*audio_player)->alc_device);

	// 音声データ デコード用のメモリを開放
	avformat_close_input(&(*audio_player)->format);
	av_free((*audio_player)->read_context);
	av_free((*audio_player)->format);

	if(((*audio_player)->flags & AUDIO_PLAYER_OPENED) != 0)
	{
		MEM_FREE_FUNC((*audio_player)->decode_buffer);
		swr_free(&(*audio_player)->swr_context);
		av_free((*audio_player)->frame);
		//avcodec_close((*audio_player)->context);
		avformat_close_input(&(*audio_player)->format);
		alDeleteSources(1, &(*audio_player)->source);
		alcMakeContextCurrent(NULL);
	}

	MEM_FREE_FUNC(*audio_player);
	*audio_player = NULL;
}

/*
* AudioPlayerPlaySound関数
* 音声再生を実行する
* 引数
* audio_player	: 音声再生用のデータ
* 返り値
*	音声再生終了:1	音声再生継続中:0
*/
int AudioPlayerPlaySound(AUDIO_PLAYER* audio_player)
{
	ALint finished = 0;				// 再生が終了した音声ソースの数
	int frame_finished = 0;			// 再生終了したフレーム

	// OpenALのコンテキストをセット
	alcMakeContextCurrent(audio_player->alc_context);

	// 音声の再生状態を取得
	alGetSourcei(audio_player->source, AL_SOURCE_STATE, &audio_player->state);
	// 再生状態でなければ再生開始
	if(audio_player->state != AL_PLAYING)
	{
		if((audio_player->flags & AUDIO_PLAYER_FILE_END) != 0)
		{
			return 1;
		}

		alSourcePlay(audio_player->source);
	}

	// 現在の音声ソースの再生が終了していたら
	alGetSourcei(audio_player->source, AL_BUFFERS_PROCESSED, &finished);
	if(finished != 0)
	{	// 終了しているので音声データの次のデータを取得する

		// 読み取った1フレーム分のデータサイズと長さ
		int data_size, length;
		// デコードしたサンプル数
		int decoded_samples;
		// ステレオデータへの変換用
		uint8 *pointers[SWR_CH_MAX];
		int i;	// for文用のカウンタ

		if((audio_player->flags & AUDIO_PLAYER_FILE_END) != 0)
		{
			if(finished == audio_player->num_buffer)
			{
				return 1;
			}
			else
			{
				return 0;
			}
		}

		pointers[0] = audio_player->decode_buffer;

		// 再生が終了している音声ソースの数分、読み込み実行
		for(i=0; i<finished;)
		{
			// 終了分をキューから外して当たらたなデータで置き換える
			alSourceUnqueueBuffers(audio_player->source, 1, &audio_player->play_buffer);

			// 音声データを1フレーム分読み込む
			while((length = av_read_frame(audio_player->format, &audio_player->packet)) >= 0)
			{	// 音声データならデコード処理へ
				if(audio_player->packet.stream_index == audio_player->stream_index)
				{
					break;
				}
			}
			if(length < 0)
			{	// データを全て読み込んだら終了
				audio_player->flags |= AUDIO_PLAYER_FILE_END;
				return 0;
			}

			// 取得したフレームのデータ全てを処理
			while(audio_player->packet.size > 0)
			{
				// デコード処理を実行
					// デコード後に欲しいバイト数を入れておく
				data_size = AUDIO_PLAYER_PLAY_BUFFER_SIZE;
				frame_finished = 0;
				length = avcodec_decode_audio4(audio_player->context,
					audio_player->frame, &frame_finished, &audio_player->packet);

				// デコード失敗したら終了
				if(length < 0)
				{
					audio_player->packet.size = 0;
					audio_player->flags |= AUDIO_PLAYER_FILE_END;
					return 0;
				}

				//if(data_size > 0)
				if(frame_finished != 0)
				{
					// ステレオデータにしてOpenALのバッファに入れる
					decoded_samples = swr_convert(audio_player->swr_context, pointers, audio_player->sample_rate,
						(const uint8_t **)audio_player->frame->extended_data, audio_player->frame->nb_samples);

					// デコードしたデータをOpenALの再生待ち行列に入れる
					alGenBuffers(1, &audio_player->play_buffer);
					alBufferData(audio_player->play_buffer, audio_player->play_format, audio_player->decode_buffer,
						decoded_samples * 2 * audio_player->channels, audio_player->sample_rate);
					alSourceQueueBuffers(audio_player->source, 1, &audio_player->play_buffer);

					// バッファに読み込んだのでカウンタを更新
					i++;
				}

				// デコードした分データ位置を進める
				audio_player->packet.size -= length;
				audio_player->packet.data += length;
			}	// 取得したフレームのデータ全てを処理
				// while(audio_player->packet.size > 0)

			// パケットのメモリを開放
			av_free_packet(&audio_player->packet);
		}	// 再生が終了している音声ソースの数分、読み込み実行
			// for(i=0; i<finished;)
	}	// if(finished != 0)

	return 0;
}

/*
* GetSoundMetaData関数
* 音声データのメタデータを取得する
* 引数
* stream	: 音声データへのポインタ
* read_func	: データ読み込み用の関数ポインタ
* seek_func	: データシーク用の関数ポインタ
* tell_func	: データ位置取得用の関数ポインタ
* 返り値
*	MEM_ALLOC_FUNCで確保したメタデータ
*/
SOUND_PROPERTY* GetSoundMetaData(
	void* stream,
	size_t (*read_func)(void* buffer, size_t block_size, size_t block_num, void* src),
	int (*seek_func)(void* stream, long offset, int whence),
	long (*tell_func)(void* stream)
)
{
	// 返り値
	SOUND_PROPERTY *ret = NULL;
	// データ読み込み用
	AUDIO_PLAYER audio_player = {0};
	// 読み込みデータ作成用
	AVProbeData probe_data = {0};
	// メタデータ読み込み用
	AVDictionaryEntry *tag = NULL;
	// 読み取ったデータバイト数
	int data_size;
	// 文字コード変換用
	char *temp_str = NULL;
	// 再生時間計算用
	FLOAT_T divide;
	// for文用のカウンタ
	int i;

	// データ読み込み関連の初期化
	audio_player.stream = stream;
	audio_player.read_func = read_func;
	audio_player.seek_func = seek_func;
	audio_player.tell_func = tell_func;

	// 音声データ読み込み用のコンテキストを作成
	audio_player.read_context = avio_alloc_context(
		// データ読み込み先のバッファ
		audio_player.buffer,
		// バッファのバイト数
		AUDIO_PLAYER_BUFFER_SIZE + FF_INPUT_BUFFER_PADDING_SIZE,
		// 書き込みフラグはOFF
		0,
		// 読み込み時に使用するデータのアドレス
		&audio_player,
		// 読み込み用関数
		(int (*)(void*, uint8_t*, int))ReadStream,
		// 書き込み用関数(書き込みは行わない)
		NULL,
		// データシーク用関数
		(int64_t (*)(void*, int64_t, int))SeekStream
	);

	// 音声データのフォーマット特定用のコンテキストを作成
	audio_player.format = avformat_alloc_context();
	// 作成したコンテキストに読み込み用のコンテキストをセット
	audio_player.format->pb = audio_player.read_context;
	// カスタムI/Oで読み込み出来るようにデータをセット
	probe_data.buf = audio_player.buffer;
	(void)seek_func(stream, 0, SEEK_END);
	data_size = tell_func(stream);
	probe_data.buf_size = min(AUDIO_PLAYER_BUFFER_SIZE + FF_INPUT_BUFFER_PADDING_SIZE, data_size);
	(void)seek_func(stream, 0, SEEK_SET);
	probe_data.filename = "";
	(void)read_func(audio_player.buffer, 1, probe_data.buf_size, stream);
	(void)seek_func(stream, 0, SEEK_SET);
	// 読み込み用コンテキストにセット
	audio_player.format->iformat = av_probe_input_format(&probe_data, 1);
	// カスタムI/Oをセットしたフラグをセット
	audio_player.format->flags = AVFMT_FLAG_CUSTOM_IO;

	// 音声データを読み込み、フォーマットを特定する
	if(avformat_open_input(&audio_player.format, "", audio_player.format->iformat, NULL) != 0)
	{
		goto func_end;
	}

	// 音声データからストリーム情報を取得する
	if(avformat_find_stream_info(audio_player.format, NULL) != 0)
	{
		goto func_end;
	}

	// 音声ストリームを探す
	audio_player.stream_index = -1;
	for(i=0; i<(int)audio_player.format->nb_streams; i++)
	{
		if(audio_player.format->streams[i]->codec->codec_type == AVMEDIA_TYPE_AUDIO)
		{
			audio_player.stream_index = i;
			break;
		}
	}
	if(audio_player.stream_index < 0)
	{	// 音声ストリーム無し
		goto func_end;
	}

	// メタデータ記憶用のメモリを確保
	ret = (SOUND_PROPERTY*)MEM_ALLOC_FUNC(sizeof(*ret));
	(void)memset(ret, 0, sizeof(*ret));

	// 再生時間を計算
	divide = 1.0 / av_q2d(audio_player.format->streams[audio_player.stream_index]->time_base);
	ret->duration = (int)(audio_player.format->streams[audio_player.stream_index]->duration / divide);

	// メタデータを取得
		// 全てのタグ情報を取得
	while((tag = av_dict_get(audio_player.format->metadata, "", tag, AV_DICT_IGNORE_SUFFIX)) != NULL)
	{	// 文字コードを判定して
		if(nmh_is_utf8(tag->value, (int)strlen(tag->value)) < 0)
		{	// UTF-8以外なら文字コード変換
			if(nmh_is_sjis(tag->value, (int)strlen(tag->value)) > 0)
			{	// Shift-JIS
				temp_str = g_convert(tag->value, -1, "SJIS", "UTF-8", NULL, NULL, NULL);
			}
			else
			{	// JIS
				temp_str = g_convert(tag->value, -1, "JIS", "UTF-8", NULL, NULL, NULL);
			}
		}
		if(strcmp("title", tag->key) == 0)
		{	// 曲目タグ
			if(temp_str != NULL)
			{
				ret->title = MEM_STRDUP_FUNC(temp_str);
			}
			else
			{
				ret->title = MEM_STRDUP_FUNC(tag->value);
			}
		}
		else if(strcmp("artist", tag->key) == 0)
		{	// アーティスト名タグ
			if(temp_str != NULL)
			{
				ret->artist = MEM_STRDUP_FUNC(temp_str);
			}
			else
			{
				ret->artist = MEM_STRDUP_FUNC(tag->value);
			}
		}
		else if(strcmp("album", tag->key) == 0)
		{	// アルバム名タグ
			if(temp_str != NULL)
			{
				ret->album = MEM_STRDUP_FUNC(temp_str);
			}
			else
			{
				ret->album = MEM_STRDUP_FUNC(tag->value);
			}
		}

		if(temp_str != NULL)
		{
			g_free(temp_str);
			temp_str = NULL;
		}
		printf("%s:%s\n", tag->key, tag->value);
	}	// メタデータを取得
			// 全てのタグ情報を取得
		// while((tag = av_dict_get(ret->format->metadata, "", tag, AV_DICT_IGNORE_SUFFIX)) != NULL)

func_end:
	avformat_close_input(&audio_player.format);

	return ret;
}

/*
* DeleteSoundMetaData関数
* 音声のメタデータを開放する
* 引数
* data	: 開放するメタデータ
*/
void DeleteSoundMetaData(SOUND_PROPERTY* data)
{
	// リストの調整
	if(data->prev != NULL)
	{
		data->prev->next = data->next;
	}
	else if(data->next != NULL)
	{
		data->next->prev = NULL;
	}
	if(data->next != NULL)
	{
		data->next->prev = data->prev;
	}
	else if(data->prev != NULL)
	{
		data->prev->next = NULL;
	}

	MEM_FREE_FUNC(data->title);
	MEM_FREE_FUNC(data->artist);
	MEM_FREE_FUNC(data->album);
	MEM_FREE_FUNC(data->path);
	MEM_FREE_FUNC(data);
}
