from setuptools import Extension, setup

ext_modules = [
    Extension(
        "pdfsharpen.unsharp.unsharp",
        sources=[
            "pdfsharpen/unsharp/py_unsharp.c",
            "pdfsharpen/unsharp/unsharp.c",
        ],
    )
]

setup(ext_modules=ext_modules)
