# EBF — Event-Based Framework

EBF is a C++ event-based framework for communication between application
components through events. It provides an event-processing loop, event
consumers, timer management, and configurable logging.

The public API is declared in the `inc/` directory. This README describes the
public interfaces and, where useful, behavior confirmed by the current
implementation and examples.

## Features

- Event-based communication between application components.
- Broadcast events and events addressed to a specific consumer.
- Custom events with optional typed payloads.
- A controllable event loop with run, pause, resume, abort, and exit operations.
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

- CMake 3.10 or later.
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
| Process one event, then return | `EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN` (`1`) | Processes one event and returns. |
| Run without an overall timeout | `EBF_MAINLOOP_TIMEOUT_INFINITE` (`UINT32_MAX`) | Waits for and processes events continuously until the loop is stopped. |
| Run for a specified duration | Any other timeout value | Runs for the specified number of milliseconds, processing events while the time budget remains. |

`Run()` with no argument uses the default timeout configured when the
framework is created. The no-argument factory configures
`EBF_MAINLOOP_TIMEOUT_INFINITE`, so `Run()` runs continuously until stopped.

The values `0` and `1` are mode selectors, not millisecond durations. To
request a finite run duration, pass the desired millisecond value other than
the three reserved constants.

#### `Exit()` versus `Abort()`

These methods intentionally have different shutdown semantics:

- `Exit()` appends an internal exit service event to the end of the event
  queue. The event processor continues handling events already ahead of that
  service event. When it reaches the exit event, it processes the request and
  leaves the main loop. Use `Exit()` when queued events should be allowed to
  complete before shutdown.
- `Abort()` does not enqueue an exit event. It allows the event currently
  being processed to finish, then exits the main loop without processing the
  remaining queued events. Use `Abort()` when the pending queue should not be
  drained.

Both operations are subject to the framework's current-state rules and can
return `EEBFResInvalidState` when the requested transition is not valid.

`Pause()` changes the framework to the paused state. `Resume()` changes it
back to the idle state; call `Run()` again to continue processing.

#### Event consumer management

```cpp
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
void SendEvent(const IEBFEvent& aEvent);
```

Clones and queues the supplied event for processing. The event type must
implement `Clone()`.

#### Timers

```cpp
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
const std::string LogType() const override;
const std::string& Name() const;
```

`Name()` returns the timer name. `LogType()` returns the event type together
with the timer name in the form `type(name)`.

### Timer-started notifications

The public types are:

- `IEBFTimerStartedEvent`
- `IEBFTimerStartedEventConsumer`
- `CEBFTimerStartedEvent`
- `CEBFTimerStartedEventConsumer`

`IEBFTimerStartedEvent` exposes:

```cpp
const std::chrono::system_clock::time_point& EndTime() const;
```

`EndTime()` returns the end time stored in the event.

`CEBFTimerStartedEvent` can be constructed with a timer name and end time, and
optionally a pointer to an `IEBFTimerStartedEventConsumer`.

A concrete consumer derives from `CEBFTimerStartedEventConsumer` and
implements:

```cpp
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
const std::chrono::system_clock::time_point& EndTime() const;
```

`CEBFTimerExpiredEvent` accepts a timer name and end time, and optionally a
pointer to an `IEBFTimerExpiredEventConsumer`.

A concrete consumer derives from `CEBFTimerExpiredEventConsumer` and
implements:

```cpp
virtual void HandleEvent(const CEBFTimerExpiredEvent& aEvent) = 0;
```

The timer manager runs independently of the event loop and enqueues timer
notifications for normal event processing. Timer callbacks therefore execute
on the thread calling `Run()`, not on the timer manager's worker thread.


## Asynchronous tasks

The asynchronous task API is declared in `IEBFAsyncTask.hpp` and
`TEBFAsyncTaskEvent.hpp`. It allows an application to submit work to the
framework without executing the task body on the event-loop thread.

### Defining and submitting a task

Derive a task from `IEBFAsyncTask` and implement `Exec()` and `Clone()`.
The framework clones the submitted task, so the task type must provide a
working copy operation through `Clone()`.

```cpp
class CExampleTask : public IEBFAsyncTask {
public:
    CExampleTask()
        : IEBFAsyncTask("example", EEBFTaskPriNormal, EBF_NO_WATCHDOG) {}

    EEBFResult Exec(IEBFramework& aFramework) override {
        // Perform the work. This runs on an async-task worker thread.
        return EEBFResOk;
    }

    std::shared_ptr<IEBFAsyncTask> Clone() const override {
        return std::make_shared<CExampleTask>(*this);
    }
};

// Submit through the framework:
const EEBFResult result = framework->ExecAsyncTask(CExampleTask());
```

The public submission method is:

```cpp
EEBFResult IEBFramework::ExecAsyncTask(const IEBFAsyncTask& aTask);
```

The framework clones the task before passing it to the internal processor.
The task name is used as its identity by the current processor, so avoid
submitting another task with a name that is already pending or active.

### Priority and execution results

Tasks carry an `EEBFTaskPriority` value. The available priorities, from
highest to lowest, are:

- `EEBFTaskPriImmediately`
- `EEBFTaskPriHigh`
- `EEBFTaskPriNormal`
- `EEBFTaskPriLow`
- `EEBFTaskPriIfPossible`

The processor queues tasks by priority and uses worker threads to execute
them. The current implementation caps the worker pool and may leave tasks
pending when no worker is available. The `IfPossible` priority is intended
for work that may be discarded when capacity is unavailable.

Submission can return `EEBFResOk`, `EEBFResPending`, `EEBFResBusy`,
`EEBFResAlreadyExists`, or another framework result depending on the
processor state and scheduling outcome. Treat the result as the submission
status; completion is reported separately through events.

### Task lifecycle events

The async-task event API provides notifications for pending, started, and
completed states. The concrete event types are:

- `CEBFAsyncTaskPendingEvent`
- `CEBFAsyncTaskStartedEvent`
- `CEBFAsyncTaskCompletedEvent`

Each event has a corresponding typed consumer interface declared in
`TEBFAsyncTaskEvent.hpp`. Subscribe consumers with the normal framework
consumer-registration API. Completion events carry the task's result; task
implementations may override `GetResult()` to return a specialized completion
event.

Task bodies execute on worker threads, while the lifecycle notifications are
sent through the framework event queue and handled by the event-loop thread.
Keep task implementations thread-safe when they access shared application
state. The framework object passed to `Exec()` is the same framework instance
used to submit the task.

**Implementation note:** thread-pool reduction is not implemented yet
(`ReduceThreadPool()` is currently empty). Do not rely on idle workers being
automatically retired.

## Logging API

Header: `IEBFLogger.hpp`

### `IEBFLogChannel`

Abstract base class for logger output channels.

```cpp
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
virtual EEBFResult SetComponentSeverity(
    char const* aComponent,
    EEBFLogSeverity aSeverity) = 0;
```

Sets the logging severity for the named component.

#### Formatted logging

```cpp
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
framework->Logger().LogInfo(
    "network", "Connected; session = %u", sessionId);
```

#### Stream-style logging

```cpp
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

### Constants

| Constant | Value / meaning |
|---|---|
| `EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN` | `0`; process queued events until the queue is empty, then return. |
| `EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN` | `1`; process one event-processing step, then return. |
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
