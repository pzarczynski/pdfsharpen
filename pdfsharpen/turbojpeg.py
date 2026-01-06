import ctypes as ct

_tj = ct.CDLL("libturbojpeg.so")

TJPF_RGB = 0
TJPF_RGBA = 7
TJSAMP_444 = 0

tjhandle = ct.c_void_p

_tj.tjInitCompress.restype = tjhandle
_tj.tjInitCompress.argtypes = []

_tj.tjDestroy.restype = ct.c_int
_tj.tjDestroy.argtypes = [tjhandle]

_tj.tjCompress2.restype = ct.c_int
_tj.tjCompress2.argtypes = [
    tjhandle,                               # handle
    ct.POINTER(ct.c_ubyte),                 # srcBuf
    ct.c_int,                               # width
    ct.c_int,                               # pitch
    ct.c_int,                               # height
    ct.c_int,                               # pixelFormat
    ct.POINTER(ct.POINTER(ct.c_ubyte)),     # jpegBuf*
    ct.POINTER(ct.c_ulong),                 # jpegSize*
    ct.c_int,                               # jpegSubsamp
    ct.c_int,                               # jpegQual
    ct.c_int,                               # flags
]

_tj.tjFree.restype = None
_tj.tjFree.argtypes = [ct.POINTER(ct.c_ubyte)]


def encode_jpeg(buf, width: int, height: int, channels: int = 4, quality: int = 90) -> bytes:
    mv = memoryview(buf)
    if not mv.contiguous:
        mv = memoryview(bytes(mv))
    if mv.readonly:
        mv = memoryview(bytearray(mv))

    if channels not in (3, 4):
        raise ValueError("channels must be 3 or 4")

    expected = width * height * channels
    if mv.nbytes < expected:
        raise ValueError("buffer too small for width*height*channels")

    pitch = width * channels
    src_ptr = (ct.c_ubyte * mv.nbytes).from_buffer(mv)

    handle = _tj.tjInitCompress()
    if not handle:
        raise RuntimeError("tjInitCompress failed")

    try:
        jpeg_buf = ct.POINTER(ct.c_ubyte)()
        jpeg_size = ct.c_ulong(0)

        pixel_fmt = TJPF_RGBA if channels == 4 else TJPF_RGB
        rc = _tj.tjCompress2(
            handle, src_ptr, width, pitch, height, pixel_fmt,
            ct.byref(jpeg_buf), ct.byref(jpeg_size),
            TJSAMP_444, int(quality), 0,
        )
        if rc != 0:
            _tj.tjDestroy(handle)
            raise RuntimeError("tjCompress2 failed")

        buf_out = ct.cast(jpeg_buf, ct.POINTER(ct.c_ubyte * jpeg_size.value))
        data = bytes(buf_out.contents)

    finally:
        if handle:
            _tj.tjDestroy(handle)
        if 'jpeg_buf' in locals() and jpeg_buf:
            _tj.tjFree(jpeg_buf)

    return data
