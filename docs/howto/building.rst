====================
Building from source
====================

uLib can be built and run on **Windows**, **macOS**, **Linux**, **FreeBSD** and **Zephyr**.
We have successfully deployed it to a wider range of platforms, including tiny microcontrollers,
with relatively minor build system setup. It can be compiled as a **static** or **shared**
library, or as an **object** library to be linked directly into your own targets.

Requirements
------------

In order to compile the library, you will need at a minimum:

- A C11 compiler, such as GCC_, LLVM_ or MSVC_. With MSVC, concurrency relies on its
  experimental C11 atomics (``/experimental:c11atomics``), which uLib enables on its own.
- CMake_ version 3.24 or later.

If you want to generate the documentation, you will also need:

- Doxygen_ version 1.8 or later.
- Python_ 3.
- *(optional)* Sphinx_ version 2.0 or later, Breathe_ and the `Read The Docs Theme`_.

Sphinx is optional as Doxygen will already generate some form of HTML docs,
though not as fancy as the ones you are viewing.

Downloading the sources
-----------------------

You can find uLib's code on its `git repository <git_url_>`_. Begin by cloning it:

.. parsed-literal::

   git clone |git_url|

Compiling
---------

The following commands allow you to build uLib:

.. code-block:: bash

   # Generate the build system
   cmake -B cmake-build -DCMAKE_BUILD_TYPE=Release

   # [Optional] Edit build settings (see "Build options")
   ccmake cmake-build

   # Build the library
   cmake --build cmake-build --config Release

   # [Optional] Install the library and its headers in <install path>
   cmake --install cmake-build --prefix <install path>

   # [Optional] Run the tests and examples
   ctest --test-dir cmake-build -C Release

   # [Optional] Build the documentation (requires -DULIB_DOCS=ON)
   cmake --build cmake-build --target ulib-docs

Tests and examples are built along with the library when uLib is the top-level project.
Build settings are described in :doc:`options`.

Linking
-------

If you're using CMake as your build system, you can link against uLib by configuring your
*CMakeLists.txt* file as follows:

.. code-block:: cmake

    # Assuming uLib's source is under "lib/ulib"
    add_subdirectory("lib/ulib")
    target_link_libraries(your-target PRIVATE ulib)

With other build systems, or when invoking the compiler directly, build uLib through CMake
first, then:

- add uLib's ``include`` directory to the header search paths;
- link against the built library;
- compile your code with the same preprocessor definitions the library was built with, as
  described in :doc:`options`. This includes ``ULIB_SHARED`` when linking the shared library.

To build uLib for Zephyr, see :doc:`zephyr`.

.. _Breathe: https://breathe.readthedocs.io
.. _CMake: https://cmake.org
.. _Doxygen: https://www.doxygen.nl
.. _GCC: https://gcc.gnu.org
.. _LLVM: https://llvm.org
.. _MSVC: https://visualstudio.microsoft.com
.. _Python: https://www.python.org
.. _Read The Docs Theme: https://sphinx-rtd-theme.readthedocs.io
.. _Sphinx: https://www.sphinx-doc.org
