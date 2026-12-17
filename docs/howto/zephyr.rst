==============
Zephyr support
==============

uLib builds for `Zephyr`_ as it does anywhere else, so vendor it and add it to your
application's *CMakeLists.txt*, configuring it through the usual CMake options. It picks up
Zephyr's toolchain on its own:

.. code-block:: cmake

    set(ULIB_CONCURRENCY ON)
    add_subdirectory("lib/ulib")
    target_link_libraries(app PRIVATE ulib)

Concurrency is off by default on Zephyr, hence the explicit ``ULIB_CONCURRENCY``. It does not
require Zephyr's POSIX subsystem. Five things are worth knowing before enabling it:

- **Thread-local storage must be enabled.** uLib relies on it, so set
  ``CONFIG_THREAD_LOCAL_STORAGE=y`` on any target whose architecture supports it. The native
  simulator is not one of them: there the host toolchain provides it.

- **Thread stacks belong to the caller.** Zephyr can only allocate them when
  ``CONFIG_DYNAMIC_THREAD`` is set, which is experimental and pulls in thread monitoring, and
  their size is then that of ``ULIB_THREAD_STACK_SIZE``. Otherwise, hand each thread a stack
  of its own:

  .. code-block:: c

     K_THREAD_STACK_DEFINE(worker_stack, 2048);

     UThread thread;
     uthread(&thread, worker, NULL);
     uthread_set_stack(&thread, worker_stack, K_THREAD_STACK_SIZEOF(worker_stack));
     uthread_start(&thread);

- **Threads must be joined.** Zephyr cannot reclaim the stack of a thread nobody joins, so
  :func:`uthread_detach` returns :enumerator:`ULIB_ERR_UNSUPPORTED`.

- **Spinning locks need the timeslicer.** :type:`USLock` is a spin lock, so on a single CPU a
  preempted holder is only rescheduled if ``CONFIG_TIMESLICING`` is enabled with a nonzero
  ``CONFIG_TIMESLICE_SIZE``. Prefer :type:`ULock` otherwise.

- **Do not synchronize from an ISR.** Blocking primitives cannot be waited on from interrupt
  context.

.. _Zephyr: https://zephyrproject.org
