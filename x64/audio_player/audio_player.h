#ifndef _INCLUDED_AUDIO_PLAYER_H_
#define _INCLUDED_AUDIO_PLAYER_H_

#include <stdio.h>
#include "libavcodec/avcodec.h"
#include "libavformat/avformat.h"
#include "libswresample/swresample.h"
#include <AL/al.h>
#include <AL/alc.h>
#include "file_list_view.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 定数
// 音声データを読み込むバッファのバイト数
#define AUDIO_PLAYER_BUFFER_SIZE 20480
// 再生バッファの数
#define AUDIO_PLAYER_PLAY_BUFFER_NUM 32
// 再生バッファのサイズ
#define AUDIO_PLAYER_PLAY_BUFFER_SIZE 8192

// 各種動作を決めるフラグ
typedef enum _eAUDIO_PLAYER_FLAGS
{
	AUDIO_PLAYER_OPENED = 0x01,
	AUDIO_PLAYER_FILE_END = 0x02
} eAUDIO_PLAYER_FLAGS;

/*
* AUDIO_PLAYER構造体
* 音声再生用のデータ
*/
typedef struct _AUDIO_PLAYER
{
	// デコード時のコンテキスト
	AVCodecContext *context;
	// 音声データのフォーマット
	AVFormatContext *format;
	// 音声データ入力用のコンテキスト
	AVIOContext *read_context;
	// 音声データのパケット
	AVPacket packet;
	// デコードするフレーム
	AVFrame *frame;
	// ステレオデータへの変換用コンテキスト
	SwrContext *swr_context;
	// 音声データへのポインタ
	void *stream;
	// データ読み込み用の関数ポインタ
	size_t (*read_func)(void*, size_t, size_t, void*);
	// データシーク用の関数ポインタ
	int (*seek_func)(void*, long, int);
	// データ位置取得用の関数ポインタ
	long (*tell_func)(void*);
	// データ破棄時に呼び出される関数のポインタ
	void (*on_destroy_func)(void*);
	// 音声データ読み込み先のバッファ
	uint8 buffer[AUDIO_PLAYER_BUFFER_SIZE + FF_INPUT_BUFFER_PADDING_SIZE];
	// OpenAL(再生実行用)のデバイスデータ
	ALCdevice *alc_device;
	// OpenAL(再生実行用)のコンテキスト
	ALCcontext *alc_context;
	// 再生音声データのソース
	ALuint source;
	// 再生音声データのバッファ
	ALuint play_buffer;
	// 再生音声データのフォーマット
	ALenum play_format;
	// デコードしたデータを入れるバッファ
	uint8 *decode_buffer;
	// 再生の状態
	ALint state;
	// 音声データのバッファの数
	int num_buffer;
	// 音声データのサンプリングレート
	int sample_rate;
	// サンプルデータのバイト数
	int sample_size;
	// 音声データ ストリームのインデックス
	int stream_index;
	// 音声データのチャンネル数
	uint8 channels;
	// フラグ
	unsigned int flags;
} AUDIO_PLAYER;

// 関数のプロトタイプ宣言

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
extern AUDIO_PLAYER* AudioPlayerNew(
	void* stream,
	size_t (*read_func)(void* buffer, size_t block_size, size_t block_num, void* src),
	int (*seek_func)(void* stream, long offset, int whence),
	long (*tell_func)(void* stream),
	SOUND_PROPERTY *meta_data,
	void (*on_destroy_func)(void*)
);

/*
* AudioPlayerDestroy関数
* 音声再生用のメモリ開放処理
* 引数
* audio_player	: 音声再生用のデータへのポインタのアドレス
*/
extern void AudioPlayerDestroy(AUDIO_PLAYER** audio_player);

/*
* AudioPlayerPlaySound関数
* 音声再生を実行する
* 引数
* audio_player	: 音声再生用のデータ
* 返り値
*	音声再生終了:1	音声再生継続中:0
*/
extern int AudioPlayerPlaySound(AUDIO_PLAYER* audio_player);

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
extern SOUND_PROPERTY* GetSoundMetaData(
	void* stream,
	size_t (*read_func)(void* buffer, size_t block_size, size_t block_num, void* src),
	int (*seek_func)(void* stream, long offset, int whence),
	long (*tell_func)(void* stream)
);

/*
* DeleteSoundMetaData関数
* 音声のメタデータを開放する
* 引数
* data	: 開放するメタデータ
*/
extern void DeleteSoundMetaData(SOUND_PROPERTY* data);

#ifdef __cplusplus
}
#endif

#endif	// #ifndef _INCLUDED_AUDIO_PLAYER_H_
