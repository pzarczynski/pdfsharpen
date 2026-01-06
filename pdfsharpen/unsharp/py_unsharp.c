#include <Python.h>
#include "unsharp.h"


static PyObject *py_unsharp_rgba(
    PyObject *self,
    PyObject *args,
    PyObject *kwds
) {
    PyObject *buf_obj = NULL;
    unsigned int width = 0;
    unsigned int height = 0;
    unsigned int channels = 4;
    unsigned int amount = 100;
    unsigned int threshold = 0;
    float radius = 1.5f;
    static char *kwlist[] = {"img", "width", "height", "channels", "amount", "threshold", "radius", NULL};

    if (!PyArg_ParseTupleAndKeywords(
            args, kwds, "OII|IIIf", kwlist,
            &buf_obj, &width, &height, &channels, &amount, &threshold, &radius)) {
        return NULL;
    }

    if (channels != 3 && channels != 4) {
        PyErr_SetString(PyExc_ValueError, "channels must be 3 or 4");
        return NULL;
    }

    Py_buffer view;
    if (PyObject_GetBuffer(buf_obj, &view, PyBUF_WRITABLE | PyBUF_CONTIG)) {
        return NULL;
    }

    const uint64_t expected = (uint64_t)width * (uint64_t)height * (uint64_t)channels;
    if (view.len < (Py_ssize_t)expected) {
        PyBuffer_Release(&view);
        PyErr_SetString(PyExc_ValueError, "buffer too small for width*height*channels bytes");
        return NULL;
    }

    unsharp_rgba(
        (uint8_t *)view.buf,
        width,
        height,
        channels,
        amount,
        threshold,
        radius
    );

    PyBuffer_Release(&view);
    Py_INCREF(buf_obj);
    return buf_obj;
}

static PyMethodDef UnsharpMethods[] = {
    {"unsharp_rgba",
     (PyCFunction)py_unsharp_rgba,
     METH_VARARGS | METH_KEYWORDS,
     "Apply unsharp mask to an RGBA uint8 writable buffer in-place."},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef unsharpmodule = {
    PyModuleDef_HEAD_INIT, "unsharp", NULL, -1, UnsharpMethods
};

PyMODINIT_FUNC PyInit_unsharp(void) {
    return PyModule_Create(&unsharpmodule);
}