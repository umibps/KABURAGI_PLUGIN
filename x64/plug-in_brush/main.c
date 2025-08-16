// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
#endif

#include <string.h>
#include <math.h>
#include "../../plug_in.h"
#include "../../brushes.h"
#include "../../anti_alias.h"
#include "../../utils.h"
#include "../../gui/GTK/utils_gtk.h"

typedef enum _eFLAGS
{
	FLAG_PRESSURE_SIZE = 0x01,
	FLAG_PRESSURE_OPACITY = 0x02,
	FLAG_ANTI_ALIAS = 0x04
} eFLAGS;

typedef struct _BRUSH_DATA
{
	gdouble r;					// ブラシのサイズ(半径)
	gdouble opacity;			// 不透明度
	gdouble outline_hardness;	// 輪郭の硬さ
	gdouble blur;				// ボケ足
	int base_size;				// x0.1, x1, x10
	int hue;					// 色相
	int luminance;				// 描画色の輝度
	gdouble before_x, before_y;	// 前回処理を行った座標
	guint32 flags;				// 筆圧、アンチエイリアス等のフラグ
} BRUSH_DATA;

/*****************************************
* ButtonPress関数                        *
* マウスクリックに対するコールバック関数 *
* 引数                                   *
* window	: 描画領域の情報             *
* x			: X座標                      *
* y			: Y座標                      *
* pressure	: 筆圧                       *
* core		: ブラシの情報               *
* state		: マウスの状態               *
*****************************************/
EXTERN void ButtonPress(
	DRAW_WINDOW* window,
	gdouble x,
	gdouble y,
	gdouble pressure,
	BRUSH_CORE* core,
	void* state
)
{
	// 左クリックならば
	if(((GdkEventButton*)state)->button == 1)
	{
		// ブラシの詳細情報にキャスト
		BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)core->brush_data)->detail_data;
		// ブラシの半径と不透明度
		gdouble r, opacity;
		// ブラシの色設定用
		HSV hsv = {(int16)brush->hue, 0, (uint8)brush->luminance};
		uint8 rgb[3];
		// 画面更新範囲の最大・最小値
		gdouble min_x, min_y, max_x, max_y;
		// 筆圧によるブラシ縮小用
		gdouble zoom;
		int height, stride;
		// 不透明部保護時のマスク用
		uint8 *mask;
		// 描画結果のコピー用
		int start_x, start_y;
		// for文用のカウンタ
		int i;

		// 筆圧でサイズ変更するかフラグを見てからブラシの半径決定
		if((brush->flags & FLAG_PRESSURE_SIZE) == 0)
		{
			r = brush->r;
			zoom = 1;
		}
		else
		{
			r = brush->r * pressure;
			zoom = 1/pressure;
		}
		// 筆圧で不透明度変更するかフラグを見てから不透明度決定
		opacity = ((brush->flags & FLAG_PRESSURE_OPACITY) == 0)
			? brush->opacity * 0.01 : brush->opacity * 0.01 * pressure;

		// マウスの座標とブラシの半径から
			// 描画する座標の最大・最小値を決定
		min_x = x - r, min_y = y - r;
		max_x = x + r + 1, max_y = y + r + 1;

		// 今回の座標を記憶
		brush->before_x = x, brush->before_y = y;

		// 描画領域からはみ出たら修正
		if(min_x < 0.0)
		{
			min_x = 0.0;
		}
		if(min_y < 0.0)
		{
			min_y = 0.0;
		}
		if(max_x > window->work_layer->width)
		{
			max_x = window->work_layer->width;
		}
		if(max_y > window->work_layer->height)
		{
			max_y = window->work_layer->height;
		}

		start_x = (int)min_x;
		start_y = (int)min_y;

		window->update.x = (int)min_x;
		window->update.y = (int)min_y;
		window->update.width = (int)max_x - window->update.x;
		stride = (int)window->update.width * 4;
		window->update.height = (int)max_y - window->update.y;
		height = (int)window->update.height;

		// 履歴作成のため、座標の最大・最小値を記憶しておく
		core->min_x = min_x, core->min_y = min_y;
		core->max_x = max_x, core->max_y = max_y;

		// 筆圧からブラシの色を設定
		hsv.s = (uint8)(pressure * 255.5);
		HSV2RGB_Pixel(&hsv, rgb);

		// ブラシのパターンを作成
		BrushCoreSetCirclePattern(core, r, brush->outline_hardness,
			brush->blur, opacity, rgb);

		// 作業レイヤーの描画内容の合成方法を通常にしてから
		cairo_set_operator(window->work_layer->cairo_p, CAIRO_OPERATOR_OVER);

		DrawCircleBrushWorkLayer(window, core, x - r, y - r,
			max_x - min_x, max_y - min_y, &mask, zoom, opacity);

		if(start_y >= 0)
		{
			for(i=0; i<height; i++)
			{
				(void)memcpy(&window->work_layer->pixels[(start_y+i)*window->work_layer->stride+start_x*4],
					&mask[(start_y+i)*window->work_layer->stride+start_x*4], stride);
			}
		}

		window->flags |= DRAW_WINDOW_UPDATE_PART;
	}
}

/***********************************************
* Motion関数                                   *
* マウスカーソルの移動に対するコールバック関数 *
* 引数                                         *
* window	: 描画領域の情報                   *
* x			: X座標                            *
* y			: Y座標                            *
* pressure	: 筆圧                             *
* core		: ブラシの情報                     *
* state		: マウスの状態                     *
***********************************************/
EXTERN void Motion(
	DRAW_WINDOW* window,
	gdouble x,
	gdouble y,
	gdouble pressure,
	BRUSH_CORE *core,
	void* state
)
{
	if(((*(GdkModifierType*)state) & GDK_BUTTON1_MASK) != 0)
	{
		// ブラシの詳細情報にキャスト
		BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)core->brush_data)->detail_data;
		// ブラシの描画半径
		gdouble r;
		// ブラシの不透明度
		gdouble opacity;
		// 描画色設定用
		HSV hsv = {(int16)brush->hue, (uint8)(pressure * 255), (uint8)brush->luminance};
		uint8 rgb[3];
		// 描画する間隔
		gdouble step;
		// 前回描画からの距離
		gdouble d;
		// 画面更新、履歴作成用の範囲決定用
		gdouble min_x, min_y, max_x, max_y;
		// 描画する中心座標
		gdouble draw_x = brush->before_x, draw_y = brush->before_y;
		// 次の描画位置決定用
		gdouble dx, dy, diff_x, diff_y;
		// 拡大・縮小率
		gdouble zoom;
		// ピクセルデータのリセット開始座標
		int start_x, start_y;
		// 更新を行う範囲の幅、高さ
		int width, height;
		// 更新範囲の一行分のバイト数
		int stride;
		// 描画時のマスクピクセルデータ
		uint8 *mask;
		// 更新時の参照・マスク
		uint8 *ref_pix, *mask_pix;
		// for文用のカウンタ
		int i, j;

		// ブラシの最終サイズを決定
			// 筆圧でサイズを変更するか
		if((brush->flags & FLAG_PRESSURE_SIZE) == 0)
		{	// 変更有
			r = brush->r;
			zoom = 1;
		}
		else
		{	// 変更無
			r = brush->r * pressure;
			zoom = 1/pressure;
		}

		// 描画を行う間隔を決定
		step = r * BRUSH_STEP;
		// 最低の描画間隔以下なら描画しない
		if(step < MIN_BRUSH_STEP)
		{
			dx = 0;
			goto skip_draw;
		}

		// 不透明度を筆圧で変更するか判定して決定
		opacity = ((brush->flags & FLAG_PRESSURE_OPACITY) == 0) ?
			brush->opacity * 0.01 : brush->opacity * 0.01 * pressure;

		// 前回描画からの変化量を計算
		dx = x-brush->before_x, dy = y-brush->before_y;
		d = sqrt(dx*dx+dy*dy);
		diff_x = step * dx/d, diff_y = step * dy/d;

		min_x = x - r*2, min_y = y - r*2;
		max_x = x + r*2, max_y = y + r*2;

		if((brush->flags & FLAG_ANTI_ALIAS) != 0)
		{
			max_x++;
			max_y++;
		}

		if(min_x < 0.0)
		{
			min_x = 0.0;
		}
		if(min_y < 0.0)
		{
			min_y = 0.0;
		}
		if(max_x > window->work_layer->width)
		{
			max_x = window->work_layer->width;
		}
		if(max_y > window->work_layer->height)
		{
			max_y = window->work_layer->height;
		}

		if(window->update.x > min_x)
		{
			window->update.width += window->update.x - (int)min_x;
			window->update.x = (int)min_x;
		}
		if(window->update.width + window->update.x < max_x)
		{
			window->update.width += (int)max_x - window->update.width + window->update.x;
		}
		if(window->update.y > min_y)
		{
			window->update.height += window->update.y - (int)min_y;
			window->update.y = (int)min_y;
		}
		if(window->update.height + window->update.y < max_y)
		{
			window->update.height += (int)max_y - window->update.height + window->update.y;
		}

		if(core->min_x > min_x)
		{
			core->min_x = min_x;
		}
		if(core->min_y > min_y)
		{
			core->min_y = min_y;
		}
		if(core->max_x < max_x)
		{
			core->max_x = max_x;
		}
		if(core->max_y < max_y)
		{
			core->max_y = max_y;
		}

		// ブラシのパターンを作成
		HSV2RGB_Pixel(&hsv, rgb);
		BrushCoreSetCirclePattern(core, r, brush->outline_hardness,
			brush->blur, opacity, rgb);

		dx = d;
		do
		{
			start_x = (int)(draw_x - r);
			start_y = (int)(draw_y - r);
			width = (int)(draw_x + r + 1);
			height = (int)(draw_y + r + 1);

			if(start_x < 0)
			{
				start_x = 0;
			}
			else if(start_x > window->work_layer->width)
			{
				goto skip_draw;
			}
			if(start_y < 0)
			{
				start_y = 0;
			}
			else if(start_y > window->work_layer->height)
			{
				goto skip_draw;
			}
			if(width > window->work_layer->width)
			{
				width = window->work_layer->width - start_x;
			}
			else
			{
				width = width - start_x;
			}
			if(height > window->work_layer->height)
			{
				height = window->work_layer->height - start_y;
			}
			else
			{
				height = height - start_y;
			}
			stride = width*4;

			if(width <= 0 || height <= 0)
			{
				goto skip_draw;
			}

			window->flags |= DRAW_WINDOW_UPDATE_PART;

			for(i=0; i<height; i++)
			{
				(void)memset(&window->mask_temp->pixels[(i+start_y)*window->mask_temp->stride+start_x*4],
					0, stride);
			}

			cairo_set_operator(window->mask_temp->cairo_p, CAIRO_OPERATOR_OVER);

			DrawCircleBrushWorkLayer(window, core, draw_x - r, draw_y - r,
				width, height, &mask, zoom, opacity);

			for(i=0; i<height; i++)
			{
				ref_pix = &window->work_layer->pixels[
					(start_y+i)*window->work_layer->stride+start_x*4];
				mask_pix = &mask[(start_y+i)*window->work_layer->stride
					+start_x*4];

				for(j=0; j<width; j++, ref_pix+=4, mask_pix+=4)
				{
					if(ref_pix[3] < mask_pix[3])
					{
						ref_pix[0] = (uint8)((uint32)(((int)mask_pix[0]-(int)ref_pix[0])
							* mask_pix[3] >> 8) + ref_pix[0]);
						ref_pix[1] = (uint8)((uint32)(((int)mask_pix[1]-(int)ref_pix[1])
							* mask_pix[3] >> 8) + ref_pix[1]);
						ref_pix[2] = (uint8)((uint32)(((int)mask_pix[2]-(int)ref_pix[2])
							* mask_pix[3] >> 8) + ref_pix[2]);
						ref_pix[3] = (uint8)((uint32)(((int)mask_pix[3]-(int)ref_pix[3])
							* mask_pix[3] >> 8) + ref_pix[3]);
					}
				}
			}

			// アンチエイリアスを適用
			if((brush->flags & FLAG_ANTI_ALIAS) != 0)
			{
				ANTI_ALIAS_RECTANGLE range = {start_x - 1, start_y - 1,
					width + 3, height + 3};
				AntiAliasLayer(window->work_layer, window->temp_layer, &range, window->app);
			}
skip_draw:
			dx -= step;
			if(dx < 1)
			{
				break;
			}
			else if(dx >= step)
			{
				draw_x += diff_x, draw_y += diff_y;
			}
			else
			{
				draw_x = x;
				draw_y = y;
			}
		} while(1);

		brush->before_x = x, brush->before_y = y;
		window->flags |= DRAW_WINDOW_UPDATE_PART;
	}
}

/*************************************************************************
* ButtonRelease関数                                                      *
* マウスのボタンが押された状態から戻った時に呼び出されるコールバック関数 *
* 引数                                                                   *
* window	: 描画領域の情報                                             *
* x			: X座標                                                      *
* y			: Y座標                                                      *
* pressure	: 筆圧                                                       *
* core		: ブラシの情報                                               *
* state		: マウスの状態                                               *
*************************************************************************/
EXTERN void ButtonRelease(
	DRAW_WINDOW* window,
	gdouble x,
	gdouble y,
	gdouble pressure,
	BRUSH_CORE *core,
	void* state
)
{
	// 左クリックのドラッグ終了なら
	if(((GdkEventButton*)state)->button == 1)
	{	// 履歴データを作成して
		AddBrushHistory(core, window->active_layer);

		// 作業レイヤーからアクティブなレイヤーに
			// ブラシの描画結果を反映する
		window->update.surface_p = cairo_surface_create_for_rectangle(
			window->active_layer->surface_p, window->update.x, window->update.y,
				window->update.width, window->update.height);
		window->update.cairo_p = cairo_create(window->update.surface_p);

		window->part_layer_blend_functions[window->work_layer->layer_mode](window->work_layer, window->active_layer, &window->update);

		(void)memset(window->work_layer->pixels, 0, window->work_layer->stride*window->work_layer->height);

		cairo_surface_destroy(window->update.surface_p);
		cairo_destroy(window->update.cairo_p);

		window->work_layer->layer_mode = LAYER_BLEND_NORMAL;
	}
}

/************************************
* DrawCursor関数                    *
* カーソルを描画する                *
* 引数                              *
* window	: キャンバスの情報      *
* x			: マウスカーソルのX座標 *
* y			: マウスカーソルのY座標 *
* data		: ブラシの詳細情報      *
************************************/
EXTERN void DrawCursor(
	DRAW_WINDOW* window,
	gdouble x,
	gdouble y,
	void* data
)
{
	// ブラシの詳細情報にキャスト
	BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)data)->detail_data;
	// キャンバスの表示倍率からカーソルのサイズを決定
	gdouble r = brush->r * window->zoom_rate;

	// disp_tempレイヤーに描画すると
		// CAIRO_OPERATOR_DIFFERENCEで画面に描画される
	cairo_set_line_width(window->disp_temp->cairo_p, 1.0);
	cairo_set_source_rgb(window->disp_temp->cairo_p, 1, 1, 1);
	cairo_arc(window->disp_temp->cairo_p, x, y, r, 0, 2*G_PI);
	cairo_stroke(window->disp_temp->cairo_p);

	// 描画範囲でクリップすることで高速化
	cairo_rectangle(window->disp_layer->cairo_p, x - r, y - r,
		(r + BRUSH_UPDATE_MARGIN) * 2, (r + BRUSH_UPDATE_MARGIN) * 2);
	cairo_clip(window->disp_layer->cairo_p);
}

/************************************************
* ButtonUpdate関数                              *
* クリック時の画面更新範囲を決定する            *
* 引数                                          *
* window	: キャンバスの情報                  *
* x			: クリック時のマウスカーソルのX座標 *
* y			: クリック時のマウスカーソルのY座標 *
* data		: ブラシの詳細データ                *
************************************************/
EXTERN void ButtonUpdate(DRAW_WINDOW* window, gdouble x, gdouble y, PLUG_IN_BRUSH* data)
{
	// 更新範囲をブラシサイズからマージンを取って決定
	gdouble r = ((BRUSH_DATA*)data->detail_data)->r * window->zoom_rate + 3;
	// キャンバスのウィジェットに更新範囲を設定
	gtk_widget_queue_draw_area(window->window, (gint)(x - r - 1),
		(gint)(y - r - 1), (gint)(r * 2 + 3), (gint)(r * 2 + 3));
}

/************************************************
* MotionUpdate関数                              *
* マウスカーソル移動時の画面更新範囲を決定する  *
* 引数                                          *
* window	: キャンバスの情報                  *
* x			: クリック時のマウスカーソルのX座標 *
* y			: クリック時のマウスカーソルのY座標 *
* data		: ブラシの詳細データ                *
************************************************/
EXTERN void MotionUpdate(DRAW_WINDOW* window, gdouble x, gdouble y, PLUG_IN_BRUSH* data)
{
	gdouble start_x, start_y;
	gdouble width, height;
	gdouble r = ((BRUSH_DATA*)data->detail_data)->r * window->zoom_rate  * 1.275 + BRUSH_UPDATE_MARGIN;

	// 前回のカーソル位置から更新範囲を決定
		// 画面からはみ出したら修正
	if(window->before_cursor_x < x)
	{
		start_x = window->before_cursor_x - r;
		width = r * 2 + x - window->before_cursor_x;
	}
	else
	{
		start_x = x - r;
		width = r * 2 + window->before_cursor_x - x;
	}

	if(window->before_cursor_y < y)
	{
		start_y = window->before_cursor_y - r;
		height = r * 2 + y - window->before_cursor_y;
	}
	else
	{
		start_y = y - r;
		height = r * 2 + window->before_cursor_y - y;
	}

	// キャンバスのウィジェットに更新範囲を設定
	gtk_widget_queue_draw_area(window->window,
		(gint)start_x, (gint)start_y, (gint)width + 2, (gint)height + 2);
}

/*****************************************
* ColorChange関数                        *
* 選択色が変更された時に呼び出される関数 *
* 引数                                   *
* color	: 選択色                         *
* data	: ブラシの詳細データ             *
*****************************************/
EXTERN void ColorChange(const uint8 color[3], void* data)
{
	BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)data)->detail_data;
	HSV hsv;
	RGB2HSV_Pixel((uint8*)color, &hsv);
	brush->hue = hsv.h;
}

/*****************************************************
* BrushDataNew関数                                   *
* ブラシの詳細データを記憶するメモリを確保する       *
* 返り値                                             *
*	確保したメモリのアドレス                         *
*****************************************************/
EXTERN void* BrushDataNew(void)
{
	void *ret = MemoryAllocate(sizeof(BRUSH_DATA));
	(void)memset(ret, 0, sizeof(BRUSH_DATA));
	return ret;
}

/****************************************************
* ScaleChange関数                                   *
* ブラシのサイズ設定ウィジェットのコールバック関数  *
* 引数                                              *
* slider	: スライダに設定されているGtkAdjustment *
* brush		: ブラシの詳細データ                    *
****************************************************/
static void ScaleChange(
	GtkAdjustment* slider,
	BRUSH_DATA* brush
)
{
	brush->r = gtk_adjustment_get_value(slider) * 0.5;
}

/*******************************************
* SettingWidgetNew関数                     *
* ブラシの設定を行うウィジェットを作成する *
* 引数                                     *
* app	: アプリケーションを管理するデータ *
* core	: ブラシの基本情報                 *
* 返り値                                   *
*	設定を行うウィジェット                 *
*******************************************/
EXTERN GtkWidget* SettingWidgetNew(APPLICATION* app, BRUSH_CORE* core)
{
#define UI_FONT_SIZE 8.0
	BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)core->brush_data)->detail_data;
	GtkWidget *vbox = gtk_vbox_new(FALSE, 2);
	GtkWidget *hbox;
	GtkWidget *brush_scale;
	GtkWidget *check_button;
	GtkWidget *label;
	GtkWidget *base_scale;
	GtkAdjustment *brush_scale_adjustment;
	char mark_up_buff[256];

	switch(brush->base_size)
	{
	case 0:
		brush_scale_adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(brush->r * 2, 0.1, 10.0, 0.1, 0.1, 0.0));
		break;
	case 1:
		brush_scale_adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(brush->r * 2, 1.0, 100.0, 1.0, 1.0, 0.0));
		break;
	default:
		brush_scale_adjustment =
			GTK_ADJUSTMENT(gtk_adjustment_new(brush->r * 2, 5.0, 500.0, 1.0, 1.0, 0.0));
		break;
	}

	{
		const char *mag_str[] = {"x 0.1", "x 1", "x 10"};
		hbox = gtk_hbox_new(FALSE, 0);
		label = gtk_label_new("");
		(void)sprintf(mark_up_buff, "<span font_desc=\"%.2f\">%s : </span>",
			UI_FONT_SIZE, app->labels->tool_box.base_scale);
		gtk_label_set_markup(GTK_LABEL(label), mark_up_buff);
		gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);

#if GTK_MAJOR_VERSION <= 2
		base_scale = gtk_combo_box_new_text();
		gtk_combo_box_append_text(GTK_COMBO_BOX(base_scale), mag_str[0]);
		gtk_combo_box_append_text(GTK_COMBO_BOX(base_scale), mag_str[1]);
		gtk_combo_box_append_text(GTK_COMBO_BOX(base_scale), mag_str[2]);
#else
		base_scale = gtk_combo_box_text_new();
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(base_scale), mag_str[0]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(base_scale), mag_str[1]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(base_scale), mag_str[2]);
#endif
		gtk_combo_box_set_active(GTK_COMBO_BOX(base_scale), brush->base_size);
		gtk_box_pack_start(GTK_BOX(hbox), base_scale, TRUE, TRUE, 0);
		gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	}

	brush_scale = SpinScaleNew(brush_scale_adjustment,
		app->labels->tool_box.brush_scale, 1);
	(void)g_signal_connect(G_OBJECT(brush_scale_adjustment), "value_changed",
		G_CALLBACK(ScaleChange), brush);
	gtk_box_pack_start(GTK_BOX(vbox), brush_scale, FALSE, TRUE, 0);

	g_object_set_data(G_OBJECT(base_scale), "scale", brush_scale);
	(void)g_signal_connect(G_OBJECT(base_scale), "changed", G_CALLBACK(SetBrushBaseScale), &brush->base_size);

	brush_scale_adjustment =
		GTK_ADJUSTMENT(gtk_adjustment_new(brush->opacity, 0.0, 100.0, 1.0, 1.0, 0.0));
	brush_scale = SpinScaleNew(brush_scale_adjustment,
		app->labels->tool_box.flow, 1);
	(void)g_signal_connect(G_OBJECT(brush_scale_adjustment), "value_changed",
		G_CALLBACK(AdjustmentChangeValueCallBackDouble), &brush->opacity);
	gtk_box_pack_start(GTK_BOX(vbox), brush_scale, FALSE, TRUE, 0);

	brush_scale_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(brush->outline_hardness,
		0, 100, 1, 1, 0));
	(void)g_signal_connect(G_OBJECT(brush_scale_adjustment), "value_changed",
		G_CALLBACK(AdjustmentChangeValueCallBackDouble), &brush->outline_hardness);
	brush_scale = SpinScaleNew(brush_scale_adjustment,
		app->labels->tool_box.outline_hardness, 1);
	gtk_box_pack_start(GTK_BOX(vbox), brush_scale, FALSE, TRUE, 0);

	brush_scale_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(brush->blur,
		0, 100, 1, 1, 0));
	(void)g_signal_connect(G_OBJECT(brush_scale_adjustment), "value_changed",
		G_CALLBACK(AdjustmentChangeValueCallBackDouble), &brush->blur);
	brush_scale = SpinScaleNew(brush_scale_adjustment,
		app->labels->tool_box.blur, 1);
	gtk_box_pack_start(GTK_BOX(vbox), brush_scale, FALSE, TRUE, 0);

	brush_scale_adjustment = GTK_ADJUSTMENT(gtk_adjustment_new(brush->luminance,
		0, 255, 1, 1, 0));
	(void)g_signal_connect(G_OBJECT(brush_scale_adjustment), "value_changed",
		G_CALLBACK(AdjustmentChangeValueCallBackInt), &brush->luminance);
	brush_scale = SpinScaleNew(brush_scale_adjustment,
		app->labels->tool_box.brightness, 0);
	gtk_box_pack_start(GTK_BOX(vbox), brush_scale, FALSE, TRUE, 0);

	hbox = gtk_hbox_new(FALSE, 0);
	label = gtk_label_new("");
	(void)sprintf(mark_up_buff, "<span font_desc=\"%.2f\">%s : </span>",
		UI_FONT_SIZE, app->labels->tool_box.pressure);
	gtk_label_set_markup(GTK_LABEL(label), mark_up_buff);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, TRUE, 0);
	check_button = gtk_check_button_new_with_label(app->labels->tool_box.scale);
	CheckButtonSetFlagsCallBack(check_button, &brush->flags, FLAG_PRESSURE_SIZE);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check_button), brush->flags & FLAG_PRESSURE_SIZE);
	gtk_box_pack_start(GTK_BOX(hbox), check_button, FALSE, TRUE, 0);
	check_button = gtk_check_button_new_with_label(app->labels->tool_box.flow);
	CheckButtonSetFlagsCallBack(check_button, &brush->flags, FLAG_PRESSURE_OPACITY);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check_button), brush->flags & FLAG_PRESSURE_OPACITY);
	gtk_box_pack_start(GTK_BOX(hbox), check_button, FALSE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, TRUE, 0);

	check_button = gtk_check_button_new_with_label(app->labels->tool_box.anti_alias);
	CheckButtonSetFlagsCallBack(check_button, &brush->flags, FLAG_ANTI_ALIAS);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check_button), brush->flags & FLAG_ANTI_ALIAS);
	gtk_box_pack_start(GTK_BOX(vbox), check_button, FALSE, TRUE, 0);

	return vbox;
}

/***************************************************
* LoadBrushSetting関数                             *
* ブラシのデータを読み込む                         *
* 引数                                             *
* core			: ブラシの基本情報                 *
* file			: .iniファイルの読み書き用データ   *
* section_name	: .iniファイルのセクション名       *
* app			: アプリケーションを管理するデータ *
***************************************************/
EXTERN void LoadBrushSetting(
	BRUSH_CORE* core,
	INI_FILE_PTR file,
	const char* section_name,
	APPLICATION* app
)
{
	BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)core->brush_data)->detail_data;
	brush->base_size = IniFileGetInteger(file, section_name, "MAGNIFICATION");
	brush->r = IniFileGetDouble(file, section_name, "SIZE") * 0.5;
	brush->opacity = IniFileGetDouble(file, section_name, "FLOW");
	brush->outline_hardness = IniFileGetDouble(file, section_name, "OUTLINE_HARDNESS");
	brush->blur = IniFileGetDouble(file, section_name, "BLUR");
	brush->luminance = IniFileGetInteger(file, section_name, "LUMINANCE");
}

/***************************************************
* SaveBrushSetting関数                             *
* ブラシのデータを書き込む                         *
* 引数                                             *
* core			: ブラシの基本情報                 *
* file			: .iniファイルの読み書き用データ   *
* section_name	: .iniファイルのセクション名       *
* app			: アプリケーションを管理するデータ *
***************************************************/
EXTERN void SaveBrushSetting(
	BRUSH_CORE* core,
	INI_FILE_PTR file,
	const char* section_name,
	APPLICATION* app
)
{
	BRUSH_DATA *brush = (BRUSH_DATA*)((PLUG_IN_BRUSH*)core->brush_data)->detail_data;
	(void)IniFileAddInteger(file, section_name, "MAGNIFICATION", brush->base_size, 10);
	(void)IniFileAddDouble(file, section_name, "SIZE", brush->r * 2, 1);
	(void)IniFileAddDouble(file, section_name, "FLOW", brush->opacity, 1);
	(void)IniFileAddDouble(file, section_name, "OUTLINE_HARDNESS", brush->outline_hardness, 1);
	(void)IniFileAddDouble(file, section_name, "BLUR", brush->blur, 1);
	(void)IniFileAddInteger(file, section_name, "LUMINANCE", brush->luminance, 10);
}

#if defined(_MSC_VER)

#ifdef _UNICODE
# if defined _M_IX86
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_IA64
#  pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
# else
#  pragma comment(linker,"/manifestdependency:\"type='win32' 
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' 
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
# endif
#endif

#pragma comment(lib, "../KABURAGI.lib")

#if defined(USE_3D_LAYER) && USE_3D_LAYER != 0
# pragma comment(lib, "OpenGL32.lib")
# pragma comment(lib, "GlU32.lib")
# ifdef TEST //_DEBUG
#  pragma comment(lib, "tbb_debug.lib")
#  pragma comment(lib, "tbb_preview_debug.lib")
#  pragma comment(lib, "tbbmalloc_debug.lib")
#  pragma comment(lib, "tbbproxy_debug.lib")
#  pragma comment(lib, "tbbmalloc_proxy_debug.lib")
#  pragma comment(lib, "BulletCollision_vs2008_debug.lib")
#  pragma comment(lib, "BulletDynamics_vs2008_debug.lib")
#  pragma comment(lib, "BulletSoftBody_vs2008_debug.lib")
#  pragma comment(lib, "ConvexDecomposition_vs2008_debug.lib")
#  pragma comment(lib, "LinearMath_vs2008_debug.lib")
#  pragma comment(lib, "OpenGLSupport_vs2008_debug.lib")
# else
#  pragma comment(lib, "../tbb.lib")
#  pragma comment(lib, "../tbb_preview.lib")
#  pragma comment(lib, "../tbbmalloc.lib")
#  pragma comment(lib, "../tbbproxy.lib")
#  pragma comment(lib, "../tbbmalloc_proxy.lib")
#  pragma comment(lib, "../BulletCollision_vs2008.lib")
#  pragma comment(lib, "../BulletDynamics_vs2008.lib")
#  pragma comment(lib, "../BulletSoftBody_vs2008.lib")
#  pragma comment(lib, "../ConvexDecomposition_vs2008.lib")
#  pragma comment(lib, "../LinearMath_vs2008.lib")
#  pragma comment(lib, "../OpenGLSupport_vs2008.lib")
# endif
#endif

# ifndef BUILD64BIT
#  if defined(USE_STATIC_LIB) && USE_STATIC_LIB != 0
#   ifdef _DEBUG
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMTD.lib")
#    pragma comment(lib, "gtk_libsd.lib")
#    pragma comment(lib, "Dnsapi.lib")
#    pragma comment(lib, "ws2_32.lib")
#    pragma comment(lib, "Shlwapi.lib")
#    pragma comment(lib, "imm32.lib")
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "usp10.lib")
cairo_surface_t *
cairo_image_surface_create_from_png (const char	*filename)
{
	return 0;
}
/*
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMTD.lib")
#    pragma comment(lib, "Dnsapi.lib")
#    pragma comment(lib, "ws2_32.lib")
#    pragma comment(lib, "pcre3d.lib")
#    pragma comment(lib, "Shlwapi.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "expat.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "freetype.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-2.0.lib")
#    pragma comment(lib, "./STATIC_LIB/giod.lib")
#    pragma comment(lib, "./STATIC_LIB/glibd.lib")
#    pragma comment(lib, "./STATIC_LIB/gmoduled.lib")
#    pragma comment(lib, "./STATIC_LIB/gobjectd.lib")
#    pragma comment(lib, "./STATIC_LIB/gthreadd.lib")
#    pragma comment(lib, "gtk-win32-2.0.lib")
#    pragma comment(lib, "intl.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "zlib.lib")
*/
#   else
#    pragma comment(lib, "./STATIC_LIB/libatk-1.0.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo-gobject.a")
#    pragma comment(lib, "./STATIC_LIB/libcairo-script-interpreter.a")
#    pragma comment(lib, "./STATIC_LIB/libcharset.a")
#    pragma comment(lib, "./STATIC_LIB/libexpat.a")
#    pragma comment(lib, "./STATIC_LIB/libffi.a")
#    pragma comment(lib, "./STATIC_LIB/libfontconfig.a")
#    pragma comment(lib, "./STATIC_LIB/libfreetype.a")
#    pragma comment(lib, "./STATIC_LIB/libgailutil.a")
#    pragma comment(lib, "./STATIC_LIB/libgdk_pixbuf-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgdk-win32-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgio-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libglib-2.0.a")
#    pragma comment(lib, "./STATIC_LIB/libgmodule-2.0.a")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-2.0.lib")
#    pragma comment(lib, "intl.lib")
#    pragma comment(lib, "libpng.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "zlib.lib")
#   endif
#  else
#  ifdef _DEBUG
#   pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#  else
#   if _MSC_VER >= 1600
#    pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#   endif
#  endif
#   if GTK_MAJOR_VERSION <= 2
#    pragma comment(lib, "../atk-1.0.lib")
#    pragma comment(lib, "../cairo.lib")
#    pragma comment(lib, "../expat.lib")
#    pragma comment(lib, "../fontconfig.lib")
#    pragma comment(lib, "../freetype.lib")
#    pragma comment(lib, "../gailutil.lib")
#    pragma comment(lib, "../gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "../gdk-win32-2.0.lib")
#    pragma comment(lib, "../gio-2.0.lib")
#    pragma comment(lib, "../glib-2.0.lib")
#    pragma comment(lib, "../gmodule-2.0.lib")
#    pragma comment(lib, "../gobject-2.0.lib")
#    pragma comment(lib, "../gthread-2.0.lib")
#    pragma comment(lib, "../gtk-win32-2.0.lib")
#    pragma comment(lib, "../intl.lib")
#    pragma comment(lib, "../libpng.lib")
#    pragma comment(lib, "../pango-1.0.lib")
#    pragma comment(lib, "../pangocairo-1.0.lib")
#    pragma comment(lib, "../pangoft2-1.0.lib")
#    pragma comment(lib, "../pangowin32-1.0.lib")
#    if defined(_M_X64) || defined(_M_IA64)
#     pragma comment(lib, "../zdll.lib")
#    else
#     pragma comment(lib, "../zlib.lib")
#    endif
#   else
#    ifdef _DEBUG
//#     pragma comment(linker, "/NODEFAULTLIB:MSVCRTD")
#    else
#     pragma comment(linker, "/NODEFAULTLIB:MSVCRT")
#    endif

#    if defined(_M_X64) || defined(_M_IA64)
#     pragma comment(lib, "libpng.lib")
#    else
#     pragma comment(lib, "libpng.lib")
#    endif
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-3.0.lib")
#    pragma comment(lib, "gio-2.0.lib")
#    pragma comment(lib, "glib-2.0.lib")
#    pragma comment(lib, "gmodule-2.0.lib")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-3.0.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "libgettextsrc-0-18-2.lib")
#    pragma comment(lib, "libgettextpo-0.lib")
#    pragma comment(lib, "libgettextlib-0-18-2.lib")
#    pragma comment(lib, "libintl-8.lib")

#    pragma comment(lib, "libatk-1.0-0.lib")
#    pragma comment(lib, "libcairo-2.lib")
#    pragma comment(lib, "libcairo-gobject-2.lib")
#    pragma comment(lib, "libcairo-script-interpreter-2.lib")
#    pragma comment(lib, "libcroco-0.6-3.lib")
#    pragma comment(lib, "libffi-6.lib")
#    pragma comment(lib, "libfontconfig-1.lib")
#    pragma comment(lib, "libfreetype-6.lib")
#    pragma comment(lib, "libgailutil-3-0.lib")
#    pragma comment(lib, "libgdk_pixbuf-2.0-0.lib")
#    pragma comment(lib, "libgdk-3-0.lib")
#    pragma comment(lib, "libgio-2.0-0.lib")
#    pragma comment(lib, "libglib-2.0-0.lib")
#    pragma comment(lib, "libgmodule-2.0-0.lib")
#    pragma comment(lib, "libgthread-2.0-0.lib")
#    pragma comment(lib, "libgtk-3-0.lib")
#    pragma comment(lib, "libjasper-1.lib")
#    pragma comment(lib, "libjpeg-9.lib")
#    pragma comment(lib, "liblzma-5.lib")
#    pragma comment(lib, "libpango-1.0-0.lib")
#    pragma comment(lib, "libpangocairo-1.0-0.lib")
#    pragma comment(lib, "libpangoft2-1.0-0.lib")
#    pragma comment(lib, "libpangowin32-1.0-0.lib")
#    pragma comment(lib, "libpixman-1-0.lib")
#    pragma comment(lib, "librsvg-2-2.lib")
#    pragma comment(lib, "libtiff-5.lib")
#    pragma comment(lib, "libxml2-2.lib")
#    pragma comment(lib, "zdll.lib")

#   endif
#  endif
# else
#  ifdef _DEBUG
#   pragma comment(linker, "/NODEFAULTLIB:LIBCMTD")
#  else
//#   pragma comment(linker, "/NODEFAULTLIB:LIBCMT")
#  endif
#  if GTK_MAJOR_VERSION <= 2
#   pragma comment(lib, "atk-1.0.lib")
#   pragma comment(lib, "cairo.lib")
#   pragma comment(lib, "expat.lib")
#   pragma comment(lib, "fontconfig.lib")
#   pragma comment(lib, "freetype.lib")
#   pragma comment(lib, "gailutil.lib")
#   pragma comment(lib, "gdk_pixbuf-2.0.lib")
#   pragma comment(lib, "gdk-win32-2.0.lib")
#   pragma comment(lib, "gio-2.0.lib")
#   pragma comment(lib, "glib-2.0.lib")
#   pragma comment(lib, "gmodule-2.0.lib")
#   pragma comment(lib, "gobject-2.0.lib")
#   pragma comment(lib, "gthread-2.0.lib")
#   pragma comment(lib, "gtk-win32-2.0.lib")
#   pragma comment(lib, "intl.lib")
#   pragma comment(lib, "libpng.lib")
#   pragma comment(lib, "pango-1.0.lib")
#   pragma comment(lib, "pangocairo-1.0.lib")
#   pragma comment(lib, "pangoft2-1.0.lib")
#   pragma comment(lib, "pangowin32-1.0.lib")
#   if defined(_M_X64) || defined(_M_IA64)
#    pragma comment(lib, "zdll.lib")
#   else
#    pragma comment(lib, "zlib.lib")
#   endif
#  else
#    pragma comment(lib, "libpng15-15.lib")
#    pragma comment(lib, "zlib.lib")
#    pragma comment(lib, "libz.dll.a")
#    pragma comment(lib, "cairo.lib")
#    pragma comment(lib, "atk-1.0.lib")
#    pragma comment(lib, "fontconfig.lib")
#    pragma comment(lib, "gailutil.lib")
#    pragma comment(lib, "gdk_pixbuf-2.0.lib")
#    pragma comment(lib, "gdk-win32-3.0.lib")
#    pragma comment(lib, "gio-2.0.lib")
#    pragma comment(lib, "glib-2.0.lib")
#    pragma comment(lib, "gmodule-2.0.lib")
#    pragma comment(lib, "gobject-2.0.lib")
#    pragma comment(lib, "gthread-2.0.lib")
#    pragma comment(lib, "gtk-win32-3.0.lib")
#    pragma comment(lib, "pango-1.0.lib")
#    pragma comment(lib, "pangocairo-1.0.lib")
#    pragma comment(lib, "pangoft2-1.0.lib")
#    pragma comment(lib, "pangowin32-1.0.lib")
#    pragma comment(lib, "intl.lib")

#    pragma comment(lib, "libatk-1.0-0.lib")
#    pragma comment(lib, "libcairo.dll.a")
#    pragma comment(lib, "libcairo-gobject.dll.a")
#    pragma comment(lib, "libcairo-script-interpreter.dll.a")
#    pragma comment(lib, "libcroco-0.6.dll.a")
#    pragma comment(lib, "libffi.dll.a")
#    pragma comment(lib, "libfontconfig.dll.a")
#    pragma comment(lib, "libfreetype.dll.a")
#    pragma comment(lib, "libgailutil-3.dll.a")
#    pragma comment(lib, "libgdk_pixbuf-2.0.dll.a")
#    pragma comment(lib, "libgdk-3.dll.a")
#    pragma comment(lib, "libgio-2.0.dll.a")
#    pragma comment(lib, "libglib-2.0.dll.a")
#    pragma comment(lib, "libgmodule-2.0.dll.a")
#    pragma comment(lib, "libgthread-2.0.dll.a")
#    pragma comment(lib, "libgtk-3.dll.a")
#    pragma comment(lib, "libjasper.dll.a")
#    pragma comment(lib, "libjpeg.dll.a")
#    pragma comment(lib, "liblzma.dll.a")
#    pragma comment(lib, "libpango-1.0.dll.a")
#    pragma comment(lib, "libpangocairo-1.0.dll.a")
#    pragma comment(lib, "libpangoft2-1.0.dll.a")
#    pragma comment(lib, "libpangowin32-1.0.dll.a")
#    pragma comment(lib, "libpixman-1.dll.a")
#    pragma comment(lib, "librsvg-2.dll.a")
#    pragma comment(lib, "libtiff.dll.a")
#    pragma comment(lib, "libtiffxx.dll.a")
#    pragma comment(lib, "libxml2.dll.a")
#  endif
# endif
#endif
