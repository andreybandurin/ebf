# EBF — Event-Based Framework

EBF is a C++ event-based framework for communication between application
components through events. It provides an event-processing loop, event
consumers, timer management, and configurable logging.

The public API is declared in the `inc/` directory. This README describes the
public interfaces and, where useful, behavior confirmed by the current
implementation and examples.

All library symbols are declared in the `ebf` namespace. Application code can
use fully qualified names such as `ebf::IEBFramework`, or add
`using namespace ebf;` after its includes.

## Features

- Event-based communication between application components.
- Broadcast events and events addressed to a specific consumer.
- Custom events with optional typed payloads.
- A controllable event loop with run, pause, resume, abort, and exit operations.
- Coordinated shutdown of framework-managed components with configurable policies.
- Named timers with finite or infinite repetition.
- Timer-expired notifications and public timer-started event types.
- Severity-based logging with configurable output channels.
- A timer manager running on a separate worker thread.

## Contents

- [Build](#build)
- [Quick start](#quick-start)
- [Architecture and event delivery](#architecture-and-event-delivery)
- [Framework API](#framework-api)
- [Events and consumers](#events-and-consumers)
- [Declaring custom events](#declaring-custom-events)
- [Timer API](#timer-api)
- [Asynchronous tasks](#asynchronous-tasks)
- [Logging API](#logging-api)
- [Common types and constants](#common-types-and-constants)
- [Public headers](#public-headers)
- [Platform support](#platform-support)
- [License](#license)

## Build

EBF uses CMake.

### Requirements

- CMake 3.24 or later.
- A C++ compiler with support for the C++11 language features used by EBF.
- On POSIX systems, a POSIX threads implementation.
- On Windows, a supported Windows compiler toolchain and the Windows SDK.

### Build the library and examples

Run these commands from the repository root:

```bash
cmake -S . -B build
cmake --build build --parallel
```

The top-level CMake configuration builds the shared library `ebf` and adds the
`example/` subdirectory.

The project maintainer has verified the library build and examples on Ubuntu 24.04 and Windows 11.

### Install and use from another CMake project

Install EBF into a prefix of your choice:

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/path/to/ebf
cmake --build build --parallel
cmake --install build
```

A downstream CMake project can then locate the installed package and link the
exported target:

```cmake
find_package(ebf 1.0 REQUIRED)

target_link_libraries(my_application
    PRIVATE ebf::ebf
)
```

The package exports the version through the public compile definitions
`EBF_VERSION_MAJOR`, `EBF_VERSION_MINOR`, `EBF_VERSION_PATCH`, and
`EBF_VERSION_STRING`. Package compatibility is checked using
`SameMajorVersion`.

## Quick start

This example creates the framework, registers a consumer, starts the event
loop, sends an event, requests framework exit, and waits for the event-loop
thread to finish.

```cpp
#include <memory>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;

EBF_DECLARE_EVENT(CPingEvent, CPingEventConsumer)

class CPingConsumer : public CPingEventConsumer {
public:
    explicit CPingConsumer(IEBFramework& aFramework)
        : mFramework(aFramework) {
        mFramework.SubscribeConsumer(this);
    }

    ~CPingConsumer() override {
        mFramework.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CPingEvent& aEvent) override {
        mFramework.Logger().Info("example")
            << "Received " << aEvent.LogType() << std::endl;
    }

private:
    IEBFramework& mFramework;
};

int main() {
    std::shared_ptr<IEBFramework> framework(IEBFramework::Create());
    if (!framework) {
        return 1;
    }

    framework->Logger().AddLogChannel(EEBFLogChannelConsole);

    // Keep the consumer alive until the event loop has stopped.
    CPingConsumer consumer(*framework);

    std::thread eventLoop([&framework]() {
        framework->Run();
    });

    framework->SendEvent(CPingEvent());

    // Exit() enqueues an internal service event. The event above is already
    // enqueued, so the loop processes it before the exit request.
    framework->Exit();

    eventLoop.join();
    return 0;
}
```

`IEBFramework::Create()` returns a raw pointer. The example wraps it in
`std::shared_ptr` to manage its lifetime.

Consumers are registered as non-owning pointers. Keep each consumer alive
while it is subscribed and while the event loop may call its handler. Stop and
join the event-loop thread before destroying consumers or the framework.

## Architecture and event delivery

The framework has an event processor and a timer manager:

- The thread that calls `IEBFramework::Run()` processes queued events and calls
  consumer handlers.
- The timer manager has its own worker thread. When a timer expires, it sends
  a timer-expired event to the framework's event queue.
- Events are queued and processed by the event processor.
- A broadcast event (created without a target consumer) is delivered to the
  subscribed consumers that are eligible to handle that event type.
- A targeted event (created with a consumer pointer) is delivered only to the
  specified consumer; it is not broadcast to the other subscribers.
- The event's target consumer is a non-owning pointer. The framework does not
  extend the consumer's lifetime.

In practice, event delivery has two dimensions: the event type determines
which typed consumer callback can handle the event, while the optional consumer
pointer determines whether delivery is broadcast or directed to one particular
consumer. Subscribe consumers before sending events that they need to receive.

The target consumer pointer stored in an event is non-owning. The pointed-to
consumer must remain alive until the event has been processed. Likewise, keep
broadcast subscribers alive until they have been unsubscribed and the event
processor has completed any pending dispatch involving them.

`HandleEvent()` runs as part of event-loop processing. Keep handlers short and
avoid blocking operations: a long-running handler delays processing of other
queued events and timer notifications.

The event declaration macros provide a typed `HandleEvent(const EVENT&)`
callback. Their generated `HandleEvent(const IEBFEvent&)` adapter uses
`dynamic_cast` inside a `try`/`catch (...)` block. Consequently, exceptions
thrown by the typed handler are also swallowed by that adapter. Do not rely on
exceptions escaping a consumer callback.

## Framework API

Header: `IEBFramework.hpp`

### `IEBFramework`

Abstract interface for the EBF framework. Instances are created through the
static factory methods.

#### Factory methods

```cpp

using namespace ebf;
static IEBFramework* Create();

static IEBFramework* Create(
    uint32_t aDefaultMainloopTimeoutMs,
    uint32_t aDefaultWatchdogTimeoutMs,
    EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo);
```

| Parameter | Description |
|---|---|
| `aDefaultMainloopTimeoutMs` | Default timeout used by `Run()`, in milliseconds. The no-argument factory uses `EBF_MAINLOOP_TIMEOUT_INFINITE`. |
| `aDefaultWatchdogTimeoutMs` | Watchdog timeout for event-loop processing, in milliseconds. `EBF_NO_WATCHDOG` disables the watchdog. |
| `aDefaultSeverity` | Default logging severity. Defaults to `EEBFLogSeverityInfo`. |

**Returns:** A pointer to an initialized framework, or `nullptr` if
initialization fails.

The caller owns the returned pointer and must release it. Copy and move
construction and assignment of `IEBFramework` are deleted.

#### Main-loop management

| Method | Description |
|---|---|
| `bool NothingToDo() const` | Returns `true` when the event processor is idle and its event queue is empty. |
| `EEBFResult Run()` | Runs the event loop using the configured default timeout. |
| `EEBFResult Run(uint32_t aMainloopTimeoutMs)` | Runs the event loop using the specified timeout or one of the special modes below. |
| `EEBFResult Pause()` | Changes the framework to the paused state. |
| `EEBFResult Resume()` | Changes a paused framework back to the idle state. Call `Run()` again to resume event processing. |
| `EEBFResult Abort()` | Closes the framework's main-loop state. |
| `EEBFResult Exit()` | Enqueues an internal exit service event. The event loop handles the request and closes. |

`Run()` is blocking. For an application that must continue doing other work,
run it on a dedicated thread.

The `Run(uint32_t)` overload supports four operating modes. Three are
selected by the named constants; the fourth uses an ordinary timeout value in
milliseconds.

| Mode | Argument | Behavior |
|---|---|---|
| Process all queued events, then return | `EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN` (`0`) | Processes events from the queue until it becomes empty, then returns. |
| Process one event, then return | `EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN` (`1`) | Processes one complete event, including delivery to all eligible consumers, then returns. |
| Run without an overall timeout | `EBF_MAINLOOP_TIMEOUT_INFINITE` (`UINT32_MAX`) | Waits for and processes events continuously until the loop is stopped. |
| Run for a specified duration | Any other timeout value | Runs for the specified number of milliseconds, processing events while the time budget remains. |

`Run()` with no argument uses the default timeout configured when the
framework is created. The no-argument factory configures
`EBF_MAINLOOP_TIMEOUT_INFINITE`, so `Run()` runs continuously until stopped.

For a finite timeout, `Run()` waits for events while time remains. It processes
as many complete events as fit within the specified duration and returns when
the timeout expires. Waiting for an event does not end the run early. Events
that remain queued when `Run()` returns are not processed by that invocation;
a later call to `Run()` can process them if the framework has not been closed.

The values `0` and `1` are mode selectors, not millisecond durations. To
request a finite run duration, pass the desired millisecond value other than
the three reserved constants.

#### `Exit()` versus `Abort()`

These methods intentionally have different shutdown semantics:

- `Exit()` appends an internal exit service event to the end of the event
  queue. Events already ahead of that service event are processed first. When
  the event processor reaches the exit event, it processes the request and
  leaves the main loop. Events enqueued after the exit service event are not
  processed by that run.
- `Abort()` closes the main loop immediately without adding an exit event.
  No further queued events are processed. If `Abort()` is called from inside
  a consumer callback, that callback is already in progress and is allowed to
  return; the event loop does not start processing another event.

Neither `Exit()` nor `Abort()` starts coordinated framework shutdown.
They only control the event loop. After `Run()` returns, the application may
call `Shutdown()` explicitly when managed components should be stopped.
Otherwise, coordinated shutdown is performed by the `IEBFramework` object's
destructor before its owned components are destroyed.

Both operations are subject to the framework's current-state rules and can
return `EEBFResInvalidState` when the requested transition is not valid.

`Pause()` changes the framework to the paused state. `Resume()` changes it
back to the idle state; call `Run()` again to continue processing.

#### Coordinated shutdown

```cpp

using namespace ebf;
EEBFResult Shutdown(uint32_t aPolicy = EBF_SF_NONE);
```

`Shutdown()` starts the coordinated shutdown of framework-managed components.
It runs the shutdown sequence on a dedicated coordinator thread. The
coordinator first asks components to prepare and start shutdown, allowing them
to reject new work and request cancellation. It then waits for active user
callbacks to leave, starts the asynchronous completion waits, and finalizes
the components. The sequence has four phases: prepare, start, wait for
completion, and finalize. Completion means that
managed shutdown has finished; it does not destroy the `IEBFramework` object.
The application must still release the framework object when it is no longer
needed.

The call's return behavior depends on the calling thread:

- A call from the thread executing `Run()` or from an AsyncTask worker returns
  `EEBFResPending` without waiting. This avoids waiting from a thread whose
  completion may itself be required by the coordinator.
- A call from another thread waits until coordinated shutdown completes and
  returns its final result.
- A call made after shutdown has already completed returns the stored final
  result.

A shutdown policy is a bit mask composed from the `EBF_SF_*` flags described
under [Common types and constants](#common-types-and-constants). The policy
requests how pending and running work should be handled. `EBF_SF_NONE` requests
a graceful shutdown without cancellation or forced thread handling.

Once shutdown has started, a subsequent call may keep the same policy or
escalate it to a stricter policy; weakening the active policy is rejected with
`EEBFResInvalidArgument`. Conflicting terminal actions for the same thread
category, or a terminal action without the corresponding cancellation flag,
are also invalid.

`Shutdown()` does not dispatch queued events and does not call `Run()` or
`Tick()` on the application's behalf. The EventProcessor participates in
coordinated shutdown: during preparation it rejects new event subscriptions
and event submissions, prevents new consumer callbacks from starting, and
discards events that have not yet been delivered. Its start phase calls
`Abort()` to wake a sleeping `Run()` call and close the main loop. A callback
that had already been admitted is allowed to finish. The coordinator waits
for the `Run()` call to return before completing the EventProcessor's
shutdown phase; the EventProcessor creates no additional thread.

The watchdog participates in this sequence. During preparation it rejects
new watchdog registrations and stops acting on pending timeout notifications.
It does not terminate watched threads as part of shutdown; each watched thread
must release its registration through `CoolDown()`. The watchdog worker exits
after all active registrations have been released.

#### Event consumer management

```cpp

using namespace ebf;
EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer);
EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer);
```

Registers or unregisters a consumer.

- A null pointer is rejected with `EEBFResInvalidArgument`.
- Subscribing an already subscribed consumer returns
  `EEBFResAlreadyExists`. A consumer can be registered only once at a time.
- Unsubscribing a consumer that is not registered, or is already unsubscribed,
  returns `EEBFResInvalidArgument`.
- Unsubscription marks the consumer for removal; cleanup is performed by the
  event processor.

The framework does not take ownership of consumer objects.

#### Sending events

```cpp

using namespace ebf;
EEBFResult SendEvent(const IEBFEvent& aEvent);
```

Clones and queues the supplied event for asynchronous processing. The event
type must implement `Clone()`. `EEBFResOk` means that the event was accepted
into the queue; it does not indicate the result of consumer processing.
`EEBFResInvalidState` is returned when the framework is not accepting new
events, including during shutdown.

#### Timers

```cpp

using namespace ebf;
EEBFResult StartTimer(
    const char* aName,
    uint32_t aTimeoutMs,
    int32_t aRepeat);

EEBFResult StopTimer(const char* aName);
```

| Parameter | Description |
|---|---|
| `aName` | Timer name. Timer names must be unique among active timers. |
| `aTimeoutMs` | Timer interval in milliseconds. |
| `aRepeat` | Number of repetitions. `EBF_TIMER_REPEAT_INFINITY` (`-1`) requests infinite repetition. |

`StartTimer()` returns `EEBFResAlreadyExists` if a timer with the same name
already exists. This prevents two active timers from sharing a name.
`StopTimer()` returns `EEBFResNoEntity` if no timer with that name exists;
otherwise it removes the timer and returns `EEBFResOk`. These return values
are part of the API's intended behavior.

#### Logger access

```cpp

using namespace ebf;
const IEBFLogger& Logger() const;
IEBFLogger& Logger();
```

Returns a reference to the framework logger, with const and mutable overloads.

## Events and consumers

Header: `IEBFEvent.hpp`

### `IEBFEvent`

Abstract base class for framework events. Its constructors are protected, so
application event types derive from it.

```cpp

using namespace ebf;
virtual std::shared_ptr<IEBFEvent> Clone() const = 0;

const std::string& Type() const;
virtual const std::string LogType() const;
const IEBFEventConsumer* Consumer() const;
```

| Method | Description |
|---|---|
| `Clone()` | Creates a shared copy of the event. Concrete event types must implement it. |
| `Type()` | Returns the event type string. |
| `LogType()` | Returns the event type string used for logging; derived types may override it. |
| `Consumer()` | Returns the optional target consumer pointer, or `nullptr` for broadcast delivery. |

The event constructors accept a type string and optionally a pointer to an
`IEBFEventConsumer`. The pointer is non-owning.

### `IEBFEventConsumer`

Abstract base class for event consumers.

```cpp

using namespace ebf;
IEBFEventConsumer(const std::string& aType);

virtual void HandleEvent(const IEBFEvent& aEvent) = 0;

const std::string& Type() const;
virtual const std::string LogType() const;
```

| Member | Description |
|---|---|
| Constructor | Initializes the consumer's type string. |
| `HandleEvent()` | Pure virtual callback invoked when an event is delivered to the consumer. |
| `Type()` | Returns the consumer type string. |
| `LogType()` | Returns the consumer type string for logging; derived classes may override it. |

A common pattern is to subscribe in the consumer constructor and unsubscribe
in its destructor. Ensure the framework outlives consumers that use it during
destruction.

## Declaring custom events

Header: `TEBFEvent.hpp`

### `TEBFDataEvent<T>`

Template base class for events carrying a payload of type `T`.

```cpp

using namespace ebf;
template <typename T>
class TEBFDataEvent : public IEBFEvent {
public:
    TEBFDataEvent(const std::string& aType, const T& aData);
    TEBFDataEvent(
        const std::string& aType,
        const T& aData,
        const IEBFEventConsumer* aConsumer);

    T& Data();
    const T& Data() const;
};
```

`Data()` provides mutable and const access to the stored payload. The payload
is copied into the event, so `T` must be copy-constructible for the provided
constructors and generated `Clone()` implementation.

### `EBF_DECLARE_EVENT(EVENT, CONSUMER)`

Declares an event class named `EVENT` and its typed consumer interface named
`CONSUMER`.

- The event derives from `IEBFEvent`.
- The consumer derives from `IEBFEventConsumer`.
- The consumer exposes a pure virtual `HandleEvent(const EVENT&)`.
- The generated event has a default constructor and a constructor accepting a
  pointer to its corresponding consumer interface.
- The generated event implements `Clone()`.

Example:

```cpp

using namespace ebf;
EBF_DECLARE_EVENT(CReadyEvent, CReadyEventConsumer)

class CReadyHandler : public CReadyEventConsumer {
public:
    void HandleEvent(const CReadyEvent& aEvent) override {
        // Handle the event.
    }
};
```

### `EBF_DECLARE_DATA_EVENT(EVENT, CONSUMER, DATA)`

Declares an event carrying a payload of type `DATA`, plus its typed consumer
interface. The generated event constructor accepts the payload by
`const DATA&` and optionally a pointer to its corresponding consumer.

Example:

```cpp
#include <string>

using namespace ebf;

EBF_DECLARE_DATA_EVENT(
    CMessageEvent,
    CMessageEventConsumer,
    std::string)

class CMessageHandler : public CMessageEventConsumer {
public:
    void HandleEvent(const CMessageEvent& aEvent) override {
        const std::string& message = aEvent.Data();
        // Process message.
    }
};
```

The macro-generated adapter dispatches to the typed callback using
`dynamic_cast`. See [Architecture and event delivery](#architecture-and-event-delivery)
for the exception-handling behavior of this adapter.

## Timer API

Header: `IEBFTimerEvent.hpp`

The framework provides timer-started and timer-expired event types. Timer
notifications are delivered through the normal event queue.

### `IEBFTimerEvent`

Base class for timer events, derived from `IEBFEvent`.

```cpp

using namespace ebf;
const std::string LogType() const override;
const std::string& Name() const;
```

`Name()` returns the timer name. `LogType()` returns the event type together
with the timer name in the form `type(name)`.

Timer names beginning with the `_EBF` prefix are reserved for internal EBF
use. Applications must not use this prefix for their own timers.

### Timer-started notifications

The public types are:

- `IEBFTimerStartedEvent`
- `IEBFTimerStartedEventConsumer`
- `CEBFTimerStartedEvent`
- `CEBFTimerStartedEventConsumer`

`IEBFTimerStartedEvent` exposes:

```cpp

using namespace ebf;
const std::chrono::system_clock::time_point& EndTime() const;
```

`EndTime()` returns the end time stored in the event.

`CEBFTimerStartedEvent` can be constructed with a timer name and end time, and
optionally a pointer to an `IEBFTimerStartedEventConsumer`.

A concrete consumer derives from `CEBFTimerStartedEventConsumer` and
implements:

```cpp

using namespace ebf;
virtual void HandleEvent(const CEBFTimerStartedEvent& aEvent) = 0;
```

### Timer-expired notifications

The public types are:

- `IEBFTimerExpiredEvent`
- `IEBFTimerExpiredEventConsumer`
- `CEBFTimerExpiredEvent`
- `CEBFTimerExpiredEventConsumer`

`IEBFTimerExpiredEvent` exposes the same accessor:

```cpp

using namespace ebf;
const std::chrono::system_clock::time_point& EndTime() const;
```

`CEBFTimerExpiredEvent` accepts a timer name and end time, and optionally a
pointer to an `IEBFTimerExpiredEventConsumer`.

A concrete consumer derives from `CEBFTimerExpiredEventConsumer` and
implements:

```cpp

using namespace ebf;
virtual void HandleEvent(const CEBFTimerExpiredEvent& aEvent) = 0;
```

The timer manager runs independently of the event loop and enqueues timer
notifications for normal event processing. Timer callbacks therefore execute
on the thread calling `Run()`, not on the timer manager's worker thread.


## Asynchronous tasks

Headers: `IEBFAsyncTask.hpp`, `IEBFAsyncTaskEvent.hpp`, and
`TEBFAsyncTaskEvent.hpp`.

An asynchronous task implements `IEBFAsyncTask::Exec()` and `Clone()`.
Submit it with `IEBFramework::ExecAsyncTask()`. The framework clones the task
and schedules it on a worker thread; the task body therefore does not block the
event-loop thread.

### Complete example

Build and run the `async-task` example from `example/async-task.cpp`. It demonstrates two task/result patterns in one program:

1. **Basic completion:** `CBasicAsyncTask::Exec()` logs a message, sleeps
   with `std::this_thread::sleep_for()`, and returns `EEBFResOk`. The default
   `IEBFAsyncTask::GetResult()` creates a `CEBFAsyncTaskCompletedEvent`.
2. **Completion with custom data:** `CDataAsyncTask` performs the same kind
   of delayed work and overrides `GetResult()`. It returns
   `CDataCompletedEvent`, derived from `CEBFAsyncTaskCompletedEvent`, carrying
   a `std::string` and a `uint32_t`. Its `Clone()` override preserves the
   derived event type when the framework queues the event.

The example registers task-name-filtered completion consumers before
submitting either task. The callbacks run on the framework event-loop thread,
inspect the result, and request framework exit after both completions have
been delivered. This keeps the example self-contained and demonstrates that
the task's worker-thread execution and event-loop callbacks are separate.

### Task interface

The public submission method is:

```cpp

using namespace ebf;
EEBFResult IEBFramework::ExecAsyncTask(const IEBFAsyncTask& aTask);
```

A task implementation must provide:

```cpp

using namespace ebf;
EEBFResult Exec(IEBFramework& aFramework) override;
std::shared_ptr<IEBFAsyncTask> Clone() const override;
```

Tasks also have a name, priority, and watchdog timeout. The task name is used
to match active/pending tasks and to route task events to consumers; use
distinct names for concurrently outstanding tasks.

Task names beginning with the `_EBF` prefix are reserved for internal EBF
use. Applications must not use this prefix for their own tasks.

### Priority and submission results

The priorities, from highest to lowest, are:

- `EEBFTaskPriImmediately`
- `EEBFTaskPriHigh`
- `EEBFTaskPriNormal`
- `EEBFTaskPriLow`
- `EEBFTaskPriIfPossible`

The processor queues tasks by priority and uses worker threads to execute
them. Submission results describe scheduling, not task completion:
`EEBFResOk` means the task was enqueued, `EEBFResPending` means it remains
in the pending queue, and `EEBFResBusy` may mean a low-priority
`IfPossible` task was discarded because capacity was unavailable.
`EEBFResAlreadyExists` indicates a task with the same name is already
pending or active. Completion is reported separately through events.

A task can fail to start after it has been accepted for scheduling. For
example, the processor may fail to create a worker thread, or a worker may
reject the task when it is assigned. In these cases the processor removes the
task from the pending queue and sends a `CEBFAsyncTaskCompletedEvent` with
the corresponding error result (`EEBFResUnknown` if worker-thread creation
failed, or the result returned by the worker if task assignment failed).
The task does not receive a `CEBFAsyncTaskStartedEvent`, because its
`Exec()` method was never called.

A task discarded because its priority is `EEBFTaskPriIfPossible` and no
worker capacity is available also receives a
`CEBFAsyncTaskCompletedEvent`, with `EEBFResLowPriority`. Thus, a
`Completed` event is the terminal notification for an accepted task even
when execution never started; consumers must not assume that every
`Completed` event is preceded by a `Started` event.

### Lifecycle and custom completion events

The built-in lifecycle event types are:

- `CEBFAsyncTaskPendingEvent`
- `CEBFAsyncTaskStartedEvent`
- `CEBFAsyncTaskCompletedEvent`

Each has a corresponding typed consumer interface in
`TEBFAsyncTaskEvent.hpp`. Consumers can be constructed with a task name to
receive events for that task, or an empty name to receive events for all tasks.

Override `GetResult(EEBFResult)` to return a specialized event derived from
`CEBFAsyncTaskCompletedEvent`. If the event adds fields, override
`Clone()` in the derived event so the queued clone retains those fields and
the dynamic type. A completion consumer receives the base
`CEBFAsyncTaskCompletedEvent&`; it can safely downcast to the custom event
type when it needs the additional payload.

Task bodies execute on worker threads. Lifecycle event consumers execute on
the event-loop thread. Protect shared application state accessed by both.
When the pool has been idle for the configured timeout, EBF can reduce it by
retiring idle worker threads.

The AsyncTask processor participates in coordinated framework shutdown. It
rejects new submissions during the prepare phase. Pending tasks are cancelled
when `EBF_SF_CANCEL_PENDING_ASYNC_TASK` is set, including tasks already assigned
to a worker but not yet started; otherwise, the processor drains the pending
queue before its workers exit. Running tasks are allowed to finish by default.
`EBF_SF_CANCEL_RUNNING_ASYNC_TASK` requests deferred cancellation on POSIX
systems, which takes effect at cancellation points; a task that never reaches
one may continue running. On Windows, the corresponding request uses
`CancelSynchronousIo`, which can interrupt pending synchronous I/O but cannot
stop arbitrary CPU-bound user code. The `DETACH` policy releases the callback
and watchdog registrations so coordinated shutdown can complete while the
worker continues; the framework object must remain alive, and its destructor
waits for detached workers before destroying owned components. The `KILL`
policy uses platform-dependent forced termination and may bypass normal thread
cleanup. The AsyncTask processor does not create a separate shutdown-wait
thread: each worker reports its exit to the processor, which publishes the
aggregate completion result through the wait context supplied by
`CEBFShutdown`. The shutdown coordinator is the only thread that waits for
that context. Worker completion and joining do not depend on the event loop
delivering completion events.
## Logging API

Header: `IEBFLogger.hpp`

### `IEBFLogChannel`

Abstract base class for logger output channels.

```cpp

using namespace ebf;
virtual EEBFResult Init();
virtual bool operator==(const IEBFLogChannel& aInstance) const;
bool IsReady() const;
EEBFLogChannel Type() const;
virtual EEBFResult Out(const char* aStr) = 0;
```

| Method | Description |
|---|---|
| `Init()` | Base implementation marks the channel ready and returns `EEBFResOk`. |
| `operator==()` | Base implementation compares channels by channel type. |
| `IsReady()` | Indicates whether the channel has been marked ready. |
| `Type()` | Returns the channel type. |
| `Out()` | Writes the supplied string to the channel; implemented by derived classes. |

### `IEBFLogger`

Abstract logger interface derived from `std::ostream`. The logging API supports
both **printf-style formatting** (a format string followed by variadic
arguments) and **C++ stream-style formatting** (message composition with
`operator<<`). Both styles use the same logger and can be used according to
the needs of the call site.

#### Initialization and channels

```cpp

using namespace ebf;
virtual EEBFResult Init() = 0;

virtual EEBFResult AddLogChannel(EEBFLogChannel aType) = 0;
virtual EEBFResult AddLogChannel(
    EEBFLogChannel aType, const char* aFilePathname) = 0;
virtual EEBFResult AddLogChannel(
    EEBFLogChannel aType, const char* aFilePathname,
    char aSeparator) = 0;
virtual EEBFResult AddLogChannel(
    EEBFLogChannel aType, const char* aPortName,
    uint32_t aBaudRate) = 0;
virtual EEBFResult AddLogChannel(
    std::shared_ptr<IEBFLogChannel> aChannel) = 0;

virtual EEBFResult RemoveLogChannel(EEBFLogChannel aType) = 0;
virtual EEBFResult RemoveLogChannel(
    EEBFLogChannel aType, const std::string& aName) = 0;
```

The overloads allow adding a channel by type, by file path, by file path and
separator, by port name and baud rate, or by supplying a custom channel object.
Available channel types are listed under
[Common types and constants](#common-types-and-constants).

#### Severity configuration

```cpp

using namespace ebf;
virtual EEBFResult SetComponentSeverity(
    char const* aComponent,
    EEBFLogSeverity aSeverity) = 0;
```

Sets the logging severity for the named component.

#### Formatted logging

```cpp

using namespace ebf;
EEBFResult Log(const char* aFormat, ...);

EEBFResult Log(
    const char* aComponent,
    EEBFLogSeverity aSeverity,
    const char* aFormat, ...);

EEBFResult LogTrace(const char* aComponent, const char* aFormat, ...);
EEBFResult LogDebug(const char* aComponent, const char* aFormat, ...);
EEBFResult LogInfo(const char* aComponent, const char* aFormat, ...);
EEBFResult LogWarning(const char* aComponent, const char* aFormat, ...);
EEBFResult LogError(const char* aComponent, const char* aFormat, ...);
EEBFResult LogPanic(const char* aComponent, const char* aFormat, ...);
```

Formatted logging methods accept a component name where applicable, a
printf-style format string, and its corresponding arguments.

Example:

```cpp

using namespace ebf;
framework->Logger().LogInfo(
    "network", "Connected; session = %u", sessionId);
```

#### Stream-style logging

```cpp

using namespace ebf;
std::ostream& Trace(const char* aComponent);
std::ostream& Debug(const char* aComponent);
std::ostream& Info(const char* aComponent);
std::ostream& Warning(const char* aComponent);
std::ostream& Error(const char* aComponent);
std::ostream& Panic(const char* aComponent);
```

These methods return an output stream for composing a message with standard
C++ stream operators. Each thread uses an independent stream buffer, so message
characters are accumulated without taking the logger's output mutex for every
character. A message is sent to the configured channels when a newline is
written (for example, with `std::endl`) or when the stream is flushed with
`std::flush`. The logger serializes completed messages when writing to its
channels.

Example:

```cpp

using namespace ebf;
framework->Logger().Info("network")
    << "Connected; session = " << sessionId << std::endl;
```

Use the printf-style overloads when a format string is convenient, or the
stream-style methods when composing a message with C++ stream operators.

#### Logging macros

The header defines convenience macros that prepend the current function name:

| Macro | Behavior |
|---|---|
| `TRACE_FUNC(ebf, comp)` | Writes the current function name at trace level. |
| `LOG_TRACE(ebf, comp, fmt, ...)` | Formatted trace message. |
| `LOG_DEBUG(ebf, comp, fmt, ...)` | Formatted debug message. |
| `LOG_INFO(ebf, comp, fmt, ...)` | Formatted informational message. |
| `LOG_WARNING(ebf, comp, fmt, ...)` | Formatted warning message. |
| `LOG_ERROR(ebf, comp, fmt, ...)` | Formatted error message. |
| `LOG_PANIC(ebf, comp, fmt, ...)` | Formatted panic message. |
| `LOG_TRACE_NA`, `LOG_DEBUG_NA`, `LOG_INFO_NA`, `LOG_WARNING_NA`, `LOG_ERROR_NA`, `LOG_PANIC_NA` | Variants for messages without additional format arguments. |

Example:

```cpp

using namespace ebf;
LOG_INFO((*framework), "application", "Started: %s", name);
LOG_INFO_NA((*framework), "application", "Initialization complete");
```

## Common types and constants

Header: `EBFGeneral.hpp`

### `EEBFResult`

| Value | Meaning |
|---|---|
| `EEBFResOk` | Operation completed successfully. |
| `EEBFResNotSupported` | Operation is not supported. |
| `EEBFResIOError` | I/O error. |
| `EEBFResNetError` | Network error. |
| `EEBFResBusy` | Resource or operation is busy. |
| `EEBFResTimeout` | Timeout occurred. |
| `EEBFResInvalidState` | Operation is invalid in the current state. |
| `EEBFResInvalidArgument` | Invalid argument. |
| `EEBFResNoMemory` | Memory allocation failed or memory is unavailable. |
| `EEBFResAccess` | Access error. |
| `EEBFResNoEntity` | Requested entity does not exist. |
| `EEBFResAlreadyExists` | Entity already exists. |
| `EEBFResFatal` | Fatal error. |
| `EEBFResUnknown` | Unknown error. |
| `EEBFResMax` | Sentinel marking the end of the declared values. |

The header also declares `StrEEBFResult[]`, a string table associated with
result codes.

### `EEBFLogSeverity`

| Value | Meaning |
|---|---|
| `EEBFLogSeverityTrace` | Trace |
| `EEBFLogSeverityDebug` | Debug |
| `EEBFLogSeverityInfo` | Information |
| `EEBFLogSeverityWarning` | Warning |
| `EEBFLogSeverityError` | Error |
| `EEBFLogSeverityPanic` | Panic |
| `EEBFLogSeverityMax` | Sentinel |

### `EEBFLogChannel`

| Value | Meaning |
|---|---|
| `EEBFLogChannelDummy` | Dummy channel |
| `EEBFLogChannelConsole` | Console output |
| `EEBFLogChannelUART` | UART output |
| `EEBFLogChannelFile` | File output |
| `EEBFLogChannelCSVFile` | CSV file output |
| `EEBFLogChannelMax` | Sentinel |
| `EEEBFLogChannelCustomOffset` | Starting offset for custom channel values (`0x100`). |

### Shutdown policy flags

The individual shutdown flags are bit masks and can be combined with bitwise
OR. They express the requested handling of pending work and worker threads.

| Flag | Meaning |
|---|---|
| `EBF_SF_NONE` | Graceful shutdown; do not request cancellation or forced thread handling. |
| `EBF_SF_CANCEL_PENDING_ASYNC_TASK` | Cancel AsyncTasks that have not started. |
| `EBF_SF_CANCEL_RUNNING_ASYNC_TASK` | Request cancellation of running AsyncTask worker threads. |
| `EBF_SF_CANCEL_RUN_THREAD` | Request cancellation of the thread executing `Run()`. |
| `EBF_SF_DETACH_CANCELLED_ASYNC_TASK` | Detach the affected AsyncTask worker thread rather than waiting for it to be joined. |
| `EBF_SF_DETACH_CANCELLED_RUN` | Detach the affected `Run()` thread rather than waiting for it to be joined. |
| `EBF_SF_KILL_CANCELLED_ASYNC_TASK` | Request forced termination of the affected AsyncTask worker thread. This is platform-dependent and may have process-wide consequences. |
| `EBF_SF_KILL_CANCELLED_RUN` | Request forced termination of the `Run()` thread. This is platform-dependent and may have process-wide consequences. |

For each thread category (AsyncTask worker and `Run()`), `DETACH` and `KILL`
are mutually exclusive alternatives to the default behavior. By default,
shutdown waits for the cancelled thread to finish and joins it. `DETACH` and
`KILL` require the corresponding `EBF_SF_CANCEL_RUNNING_ASYNC_TASK` or
`EBF_SF_CANCEL_RUN_THREAD` flag.
Forced termination is inherently unsafe: on some platforms it can terminate
the entire process, and on others it can bypass normal C++ cleanup. Detaching
also means the framework no longer joins that thread; the application must
ensure that code still running in the detached thread cannot access destroyed
objects.

### Aggregate shutdown policies

These convenience macros combine individual flags. They are bit masks, not
ordinal severity values.

| Policy | Combined behavior |
|---|---|
| `EBF_SF_NONE` | Graceful shutdown. |
| `EBF_SF_CANCEL_PENDING` | Cancel pending AsyncTasks. |
| `EBF_SF_CANCEL_RUNNING` | Cancel pending AsyncTasks, request cancellation of running AsyncTasks, and request cancellation of the `Run()` thread. |
| `EBF_SF_DETACH_CANCELLED` | `EBF_SF_CANCEL_RUNNING` plus detach cancelled AsyncTask and `Run()` threads. |
| `EBF_SF_KILL_CANCELLED` | `EBF_SF_CANCEL_RUNNING` plus forced termination requests for cancelled AsyncTask and `Run()` threads. |

A policy may be escalated after shutdown starts, but not weakened. For
example, adding cancellation or moving from the default wait-and-join behavior
to `DETACH` or `KILL` is an escalation. Removing an active flag or selecting
a less strict terminal mode is rejected. The `EBF_SF_CANCEL_PENDING` aggregate applies only to pending
AsyncTasks; queued events are governed by `Run()`, `Exit()`, and `Abort()`, not
by a shutdown policy flag.

### Constants

| Constant | Value / meaning |
|---|---|
| `EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN` | `0`; process queued events until the queue is empty, then return. |
| `EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN` | `1`; process one complete event for all eligible consumers, then return. |
| `EBF_MAINLOOP_TIMEOUT_INFINITE` | `UINT32_MAX`; no fixed overall event-loop timeout. |
| `EBF_TIMER_REPEAT_INFINITY` | `-1`; infinite timer repetition. |
| `EBF_NO_WATCHDOG` | `0`; disables the main-loop watchdog. |

## Public headers

| Header | Public declarations |
|---|---|
| `EBFGeneral.hpp` | Result, logging severity and channel enums; framework constants. |
| `IEBFEvent.hpp` | `IEBFEvent`, `IEBFEventConsumer`. |
| `IEBFramework.hpp` | `IEBFramework` factory and framework interface. |
| `TEBFEvent.hpp` | `TEBFDataEvent<T>`, `EBF_DECLARE_EVENT`, `EBF_DECLARE_DATA_EVENT`. |
| `IEBFTimerEvent.hpp` | Timer event and timer consumer interfaces; concrete started/expired event types. |
| `IEBFLogger.hpp` | `IEBFLogger`, `IEBFLogChannel`, logging macros. |

## Platform support

The project maintainer has verified the library build and examples on:

- Ubuntu 24.04.
- Windows 11.

The implementation contains platform-specific code paths for POSIX systems
and Windows. Build with a CMake generator and compiler toolchain appropriate
for the target operating system.

## License

EBF is distributed under the GNU General Public License, version 3. See
[LICENSE](LICENSE) for the full license text.
