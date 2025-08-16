// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
#endif

#include <Python.h>
#include <numpy/arrayobject.h>
#include "../../plug_in.h"
#include "python_environment.h"
#include "paints_chainer.h"

#ifdef _OPENMP
# include <omp.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

static PyObject* GetImageWidth(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	PyObject *object;

	if(PyArg_ParseTuple(args, "O", &object) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}

	return PyLong_FromLong((long)((value == NULL) ? 0 : value->target_canvas->width));
}

static PyObject* GetImageHeight(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	PyObject *object;

	if(PyArg_ParseTuple(args, "O", &object) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}

	return PyLong_FromLong((long)((value->target_canvas == NULL) ? 0 : value->target_canvas->height));
}

#define GET_GRAY_VALUE_FROM_RGBA(R, G, B, A) \
	((((R) + (G) + (B)) / 3) * (A) / 255)

static PyObject* GetImagePixels(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	LAYER *reference_layer;
	PyObject *object;
	PyArrayObject *pixels;
	NpyIter *iter;
	NpyIter_IterNextFunc *next_function;
	unsigned char **pixel_pointer;
	unsigned char *data;
	unsigned char *in;
	npy_intp *stride_pointer, *inner_size_pointer;
	int stride, out_stride;
	int num_data = 0;
	int i;

	if(PyArg_ParseTuple(args, "OO!", &object, &PyArray_Type, &pixels) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}
	else
	{
		goto catch_error;
	}

	if(value == NULL)
	{
		goto catch_error;
	}

	if(value->reference_layer == NULL)
	{
		return PyLong_FromLong(0);
	}
	reference_layer = value->reference_layer;

	if((iter = NpyIter_New(pixels, NPY_ITER_READWRITE | NPY_ITER_EXTERNAL_LOOP | NPY_ITER_REFS_OK,
		NPY_KEEPORDER, NPY_NO_CASTING, NULL))== NULL)
	{
		goto catch_error;
	}

	next_function = NpyIter_GetIterNext(iter, NULL);
	stride = value->target_canvas->width * 4;
	out_stride = value->target_canvas->width * 3;
	pixel_pointer = (unsigned char**)NpyIter_GetDataPtrArray(iter);
	stride_pointer = NpyIter_GetInnerStrideArray(iter);
	inner_size_pointer = NpyIter_GetInnerLoopSizePtr(iter);
	in = reference_layer->pixels;

	stride = value->target_canvas->width * 4;

	do
	{
		npy_intp stride = *stride_pointer;
		npy_intp count = *inner_size_pointer;
		data = *pixel_pointer;

		while(count--)
		{
			for(i=0; i<stride; i++)
			{
				data[i] = in[i];
			}
			in += stride;
			data += stride;
		}
	} while(next_function(iter) != 0);

	NpyIter_Deallocate(iter);

	return PyLong_FromLong(0);

catch_error:
	PyErr_Print();

	return NULL;
}

static PyObject* GetImageGrayScale(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	PyObject *object;
	PyArrayObject *pixels;
	NpyIter *iter;
	NpyIter_IterNextFunc *next_function;
	unsigned char **pixel_pointer;
	unsigned char *in;
	int stride;
	int x, y;

	if(PyArg_ParseTuple(args, "OO!", &object, &PyArray_Type, &pixels) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}
	else
	{
		goto catch_error;
	}

	if(value == NULL)
	{
		goto catch_error;
	}

	if((iter = NpyIter_New(pixels, NPY_ITER_READWRITE, NPY_KEEPORDER, NPY_NO_CASTING, NULL))
		== NULL)
	{
		goto catch_error;
	}

	next_function = NpyIter_GetIterNext(iter, NULL);

	if(value->line_layer_is_canvas != FALSE)
	{
		in = value->target_canvas->mixed_layer->pixels;
	}
	else
	{
		in = value->target_canvas->temp_layer->pixels;
		(void)memcpy(in, value->target_canvas->back_ground,
			value->target_canvas->stride * value->target_canvas->height);
		value->target_canvas->app->layer_blend_functions[value->line_layer->layer_mode](
			value->line_layer, value->target_canvas->temp_layer);
	}

	stride = value->target_canvas->stride;
	y = 0;
	
	for(y=0; y<value->target_canvas->height; y++)
	{
		for(x=0; x<value->target_canvas->width && next_function(iter) != 0; x++)
		{
			pixel_pointer = (unsigned char**)NpyIter_GetDataPtrArray(iter);
			pixel_pointer[0][0] = GET_GRAY_VALUE_FROM_RGBA(
				in[y*stride+x*4+0], in[y*stride+x*4+1],
					in[y*stride+x*4+2], in[y*stride+x*4+3]);
		}
	}
	
	NpyIter_Deallocate(iter);

	return PyLong_FromLong(0);

catch_error:
	PyErr_Print();

	return NULL;
}

static PyObject* GetImageFloatGrayScale(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	PyObject *object;
	PyArrayObject *pixels;
	NpyIter *iter;
	NpyIter_IterNextFunc *next_function;
	float **pixel_pointer;
	unsigned char *in;
	int stride;
	int x, y;

	if(PyArg_ParseTuple(args, "OO!", &object, &PyArray_Type, &pixels) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}
	else
	{
		goto catch_error;
	}

	if(value == NULL)
	{
		goto catch_error;
	}

	if((iter = NpyIter_New(pixels, NPY_ITER_READWRITE, NPY_KEEPORDER, NPY_NO_CASTING, NULL))
		== NULL)
	{
		goto catch_error;
	}

	if(value->line_layer_is_canvas != FALSE)
	{
		in = value->target_canvas->mixed_layer->pixels;
	}
	else
	{
		in = value->target_canvas->temp_layer->pixels;
		(void)memcpy(in, value->target_canvas->back_ground,
			value->target_canvas->stride * value->target_canvas->height);
		value->target_canvas->app->layer_blend_functions[value->line_layer->layer_mode](
			value->line_layer, value->target_canvas->temp_layer);
	}

	next_function = NpyIter_GetIterNext(iter, NULL);

	stride = value->target_canvas->stride;
	y = 0;
	for(y=0; y<value->target_canvas->height; y++)
	{
		for(x=0; x<value->target_canvas->width && next_function(iter) != 0; x++)
		{
			pixel_pointer = (float**)NpyIter_GetDataPtrArray(iter);
			pixel_pointer[0][0] = (float)GET_GRAY_VALUE_FROM_RGBA(
				in[y*stride+x*4+0], in[y*stride+x*4+1],
					in[y*stride+x*4+2], in[y*stride+x*4+3]);
		}
	}

	NpyIter_Deallocate(iter);

	return PyLong_FromLong(0);

catch_error:
	PyErr_Print();

	return NULL;
}

typedef double lanczos_float;
#define SIN sin
#define FABS fabs

typedef struct _LANCZOS
{
	unsigned char *source;
	int base_width, base_height;
	lanczos_float n;
	unsigned char *result;
	int target_width, target_height;
} LANCZOS;

static lanczos_float Sinc(lanczos_float x)
{
#define MATH_PI ((lanczos_float)3.1415926535897932384626433832795)
	if(x == (lanczos_float)0.0)
	{
		return (lanczos_float)1.0;
	}
	return SIN(MATH_PI * x) / (MATH_PI * x);
}

static lanczos_float Lanczos(lanczos_float x, lanczos_float n)
{
	if(FABS(x) >= n)
	{
		return (lanczos_float)0.0;
	}
	return Sinc(x) * Sinc(x / n);
}

static void InterpolateLanczos(
	LANCZOS* lanczos,
	lanczos_float source_x,
	lanczos_float source_y,
	lanczos_float range_x,
	lanczos_float range_y,
	lanczos_float* weight_buffer_x,
	lanczos_float* weight_buffer_y,
	int target_x,
	int target_y
)
{
#define CLAMP(VALUE, MINIMUM, MAXIMUM) (((VALUE) < (MINIMUM)) ? (MINIMUM) : (((VALUE) > (MAXIMUM)) ? (MAXIMUM) : (VALUE)))
	lanczos_float r = 0, g = 0, b = 0, a = 0;
	lanczos_float scale_correction_x = lanczos->n / range_x;
	lanczos_float scale_correction_y = lanczos->n / range_y;
	lanczos_float total_weight = 0;
	int first_x, first_y, last_x, last_y;
	int x, y;

	first_x = (int)CLAMP(source_x - range_x + (lanczos_float)0.5, (lanczos_float)0.0, lanczos->base_width + 1);
	first_y = (int)CLAMP(source_y - range_y + (lanczos_float)0.5, (lanczos_float)0.0, lanczos->base_height + 1);
	last_x = (int)CLAMP(source_x + range_x - (lanczos_float)0.5, (lanczos_float)0.0, lanczos->base_width + 1);
	last_y = (int)CLAMP(source_y + range_y - (lanczos_float)0.5, (lanczos_float)0.0, lanczos->base_height + 1);

	for(x = first_x; x <= last_x; x++)
	{
		lanczos_float diff = (x + (lanczos_float)0.5 - source_x) * scale_correction_x;
		weight_buffer_x[x - first_x] = Lanczos(diff, lanczos->n);
	}

	for(y = first_y; y <= last_y; y++)
	{
		lanczos_float diff = (y + (lanczos_float)0.5 - source_y) * scale_correction_y;
		weight_buffer_y[y - first_y] = Lanczos(diff, lanczos->n);
	}

	for(y=first_y; y<last_y; y++)
	{
		for(x=first_x; x<last_x; x++)
		{
			lanczos_float weight = weight_buffer_x[x - first_x] * weight_buffer_y[y - first_y];
			int index = y * lanczos->base_width * 4 + x * 4;
			if(weight == (lanczos_float)0.0)
			{
				continue;
			}
			total_weight += weight;
			if(lanczos->source[index + 3] == 0)
			{
				continue;
			}
			r += lanczos->source[index + 0] * weight;
			g += lanczos->source[index + 1] * weight;
			b += lanczos->source[index + 2] * weight;
			a += lanczos->source[index + 3] * weight;
		}
	}

	if(total_weight != 0.0)
	{
		r /= total_weight;
		g /= total_weight;
		b /= total_weight;
		a /= total_weight;
	}

	{
		int index = target_y * lanczos->target_width * 4 + target_x * 4;
		lanczos->result[index + 0] = (unsigned char)((r > 255) ? 255 : r);
		lanczos->result[index + 1] = (unsigned char)((g > 255) ? 255 : g);
		lanczos->result[index + 2] = (unsigned char)((b > 255) ? 255 : b);
		lanczos->result[index + 3] = (unsigned char)((a > 255) ? 255 : a);
	}
}

static void ResizeLanczos(
	unsigned char* source,
	int base_width,
	int base_height,
	unsigned char* out,
	int target_width,
	int target_height,
	int range
)
{
	LANCZOS lanczos;
	lanczos_float scale_x = (lanczos_float)target_width / base_width;
	lanczos_float scale_y = (lanczos_float)target_height / base_height;
	lanczos_float unit_x = (lanczos_float)1.0 / scale_x;
	lanczos_float unit_y = (lanczos_float)1.0 / scale_y;
	lanczos_float range_x = (lanczos_float)range;
	lanczos_float range_y = (lanczos_float)range;
	lanczos_float correction_x = unit_x * (lanczos_float)0.5;
	lanczos_float correction_y = unit_y * (lanczos_float)0.5;
	lanczos_float *weight_buffer_x;
	lanczos_float *weight_buffer_y;
	lanczos_float *buffer_x = NULL;
	lanczos_float *buffer_y = NULL;
	int y;

	lanczos.source = source;
	lanczos.base_width = base_width;
	lanczos.base_height = base_height;
	lanczos.result = out;
	lanczos.target_width = target_width;
	lanczos.target_height = target_height;
	lanczos.n = (lanczos_float)range;
#ifdef _OPENMP
	weight_buffer_x = (lanczos_float*)malloc(sizeof(lanczos_float) * (range * 2 + 2) * omp_get_max_threads());
	weight_buffer_y = (lanczos_float*)malloc(sizeof(lanczos_float) * (range * 2 + 2) * omp_get_max_threads());
#else
	buffer_x = weight_buffer_x = (lanczos_float*)malloc(sizeof(lanczos_float) * (range * 2 + 2));
	buffer_y = weight_buffer_y = (lanczos_float*)malloc(sizeof(lanczos_float) * (range * 2 + 2));
#endif

	if(unit_x > 1)
	{
		range_x *= unit_x;
	}
	if(unit_y > 1)
	{
		range_y *= unit_y;
	}

#ifdef _OPENMP
# pragma omp parallel for firstprivate(target_width, target_height, lanczos, unit_x, unit_y, correction_x, correction_y, buffer_x, buffer_y)
#endif
	for(y=0; y<target_height; y++)
	{
		int x;

#ifdef _OPENMP
		int thread_id = omp_get_thread_num();
		buffer_x = &weight_buffer_x[(range * 2 + 2) * thread_id];
		buffer_y = &weight_buffer_y[(range * 2 + 2) * thread_id];
#endif

		for(x=0; x<target_width; x++)
		{
			lanczos_float source_x = unit_x * x + correction_x;
			lanczos_float source_y = unit_y * y + correction_y;
			InterpolateLanczos(&lanczos, source_x, source_y, range_x, range_y,
				buffer_x, buffer_y, x, y);
		}
	}

	free(weight_buffer_y);
	free(weight_buffer_x);
}

static PyObject* ReturnImagePixels(PyObject* self, PyObject* args)
{
	PLUG_IN_VALUES *value = NULL;
	PyObject *object;
	PyArrayObject *pixels;
	NpyIter *iter;
	NpyIter_IterNextFunc *next_function;
	unsigned char **pixel_pointer;
	unsigned char *data;
	unsigned char *out;
	unsigned char *result;
	npy_intp *stride_pointer, *inner_size_pointer;
	int stride, out_stride;
	int width, height;
	int x, y;
	int i;

	if(PyArg_ParseTuple(args, "OO!ii", &object, &PyArray_Type, &pixels, &width, &height) != 0)
	{
		value = (PLUG_IN_VALUES*)PyCapsule_GetPointer(object, "value_pointer");
	}
	else
	{
		goto catch_error;
	}

	if(value == NULL)
	{
		goto catch_error;
	}

	if((iter = NpyIter_New(pixels, NPY_ITER_READONLY | NPY_ITER_EXTERNAL_LOOP | NPY_ITER_REFS_OK,
		NPY_KEEPORDER, NPY_NO_CASTING, NULL)) == NULL)
	{
		goto catch_error;
	}

	next_function = NpyIter_GetIterNext(iter, NULL);
	stride = height * 4;
	out_stride = width * 3;
	pixel_pointer = (unsigned char**)NpyIter_GetDataPtrArray(iter);
	stride_pointer = NpyIter_GetInnerStrideArray(iter);
	inner_size_pointer = NpyIter_GetInnerLoopSizePtr(iter);
	result = out = (unsigned char*)malloc(value->target_canvas->height * value->target_canvas->stride);
	value->result = (unsigned char*)malloc(value->target_canvas->stride * value->target_canvas->height);

	do
	{
		npy_intp stride = *stride_pointer;
		npy_intp count = *inner_size_pointer;
		data = *pixel_pointer;

		while(count--)
		{
			for(i=0; i<stride; i++)
			{
				out[i] = data[i];
			}
			out += stride;
			data += stride;
		}
	} while(next_function(iter) != 0);

	for(y=0; y<width; y++)
	{
		for(x=0; x<height; x++)
		{
			value->result[y*stride+x*4+0] = result[x*out_stride+y*3+0];
			value->result[y*stride+x*4+1] = result[x*out_stride+y*3+1];
			value->result[y*stride+x*4+2] = result[x*out_stride+y*3+2];
			value->result[y*stride+x*4+3] = 0xFF;
		}
	}

	//if(width != value->target_canvas->width || height != value->target_canvas->height)
	{
		unsigned char *source = value->result;
		value->result = (unsigned char*)malloc(value->target_canvas->height * value->target_canvas->width * 4);
		ResizeLanczos(source, height, width, value->result, value->target_canvas->width, value->target_canvas->height, 3);
		free(source);
	}

	NpyIter_Deallocate(iter);

	return PyLong_FromLong(0);

catch_error:
	PyErr_Print();

	return NULL;
}

PyMODINIT_FUNC PyInit_canvas(void)
{
	static struct PyMethodDef methods[] =
	{
		{"get_image_width", (PyCFunction)GetImageWidth, METH_VARARGS, "Get image width"},
		{"get_image_height", (PyCFunction)GetImageHeight, METH_VARARGS, "Get image height"},
		{"get_image_pixels", (PyCFunction)GetImagePixels, METH_VARARGS, "Get image pixels"},
		{"get_image_gray_scale", (PyCFunction)GetImageGrayScale, METH_VARARGS, "Get image gray scale"},
		{"get_image_float_value_gray_scale", (PyCFunction)GetImageFloatGrayScale, METH_VARARGS, "Get image float value of gray scale"},
		{"return_image_pixels", (PyCFunction)ReturnImagePixels, METH_VARARGS, "Return image pixels"},
		{NULL, NULL, 0, NULL}
	};

	static struct PyModuleDef module =
	{
		PyModuleDef_HEAD_INIT,
		"canvas",
		NULL,
		-1,
		methods
	};

	// これ呼ばないとPyArg_ParseTupleにPyArray_TYPE指定するとクラッシュします
	import_array();

	return PyModule_Create(&module);
}

void ColorizeErrorMessage(
	void (*error_message_func)(const char* utf8_message, void* error_message_data),
	void* error_message_data
)
{
	PyObject *exception_object, *error_message_object, *trace_back_object;
	char error_message_string[4096] = "Colorize Error Occurred.\n";
	char *message;

	PyErr_Fetch(&exception_object, &error_message_object, &trace_back_object);

	if(exception_object != NULL)
	{
		message = PyUnicode_AsUTF8(exception_object);
		if(message != NULL)
		{
			(void)strcat(error_message_string, message);
		}
	}

	if(error_message_object != NULL)
	{
		message = PyUnicode_AsUTF8(error_message_object);
		if(message != NULL)
		{
			(void)strcat(error_message_string, message);
		}
	}

	if(trace_back_object != NULL)
	{
		char temp_string[4096];
		(void)strcpy(temp_string, error_message_string);
		(void)sprintf(temp_string, "%s line:%d", temp_string, ((PyTracebackObject*)trace_back_object)->tb_lineno);
	}

	error_message_func(error_message_string, error_message_data);
	PyErr_Print();
}

static void DefaultMessageFunction(const char* locale_message, void* error_message_data)
{
	(void)fprintf(stderr, locale_message);
}

int Colorize(
	PLUG_IN_VALUES* value,
	const char* python_path,
	const char* paints_chainer_path,
	void (*error_message_func)(const char* utf8_message, void* error_message_data),
	void* error_message_data
)
{
	PyObject *pointer_object;
	PyObject *colorize_module;
	PyObject *python_name;
	PyObject *python_dictionary;
	PyObject *python_class;
	PyObject *python_instance;

	if(error_message_func == NULL)
	{
		error_message_func = DefaultMessageFunction;
	}

	if(Py_IsInitialized() == 0)
	{	// 初回呼び出しのみ環境変数やPythonの初期か関数呼び出し
			// PyFinalizeEx()してもNumPyまわりが上手く解放されないっぽい
		SetPythonEnvironment(python_path);
		AddEnvironmentValue("PYTHONPATH", paints_chainer_path);
		Py_NoSiteFlag = 1;
	
		PyImport_AppendInittab("canvas", PyInit_canvas);

		Py_Initialize();
	}
	else
	{	// NumPyのみ登録しなおしておく
		import_array();
	}

	pointer_object = PyCapsule_New((void*)value, "value_pointer", NULL);
	python_name = PyUnicode_FromString("colorize_image");
	if((colorize_module = PyImport_Import(python_name)) == NULL)
	{
		goto catch_error;
	}

	if(PyModule_AddObject(colorize_module, "active_canvas", pointer_object) < 0)
	{
		goto catch_error;
	}

	if(colorize_module != NULL)
	{
		python_dictionary = PyModule_GetDict(colorize_module);
	}
	else
	{
		goto catch_error;
	}

	if((python_dictionary = PyModule_GetDict(colorize_module)) == NULL)
	{
		goto catch_error;
	}

	if((python_class = PyDict_GetItemString(python_dictionary, "Colorizer")) == NULL)
	{
		goto catch_error;
	}

	if(PyCallable_Check(python_class) == 0)
	{
		goto catch_error;
	}
	python_instance = PyObject_CallObject(python_class, NULL);

	(void)PyObject_CallMethod(python_instance, "load_model", "s", paints_chainer_path);
	(void)PyObject_CallMethod(python_instance, "set_image_size", NULL);
	PyErr_Print();
	(void)PyObject_CallMethod(python_instance, "colorize", NULL);

	return 0;

catch_error:

	ColorizeErrorMessage(error_message_func, error_message_data);

	return -1;
}

#ifdef __cplusplus
}
#endif
