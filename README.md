# EBF — Event-Based Framework

EBF is a C++ event-based framework that provides a central event loop, event
consumers, timer events, and logging facilities. Application components
communicate by sending events to the framework and subscribing consumers to
receive them.

This document describes the public interfaces declared in `inc/`. Implementation details that are not exposed
by those headers are intentionally not specified here.

## Contents

- [Main concepts](#main-concepts)
- [Quick start](#quick-start)
- [Framework API](#framework-api)
- [Events and consumers](#events-and-consumers)
- [Declaring custom events](#declaring-custom-events)
- [Timer API](#timer-api)
- [Logging API](#logging-api)
- [Common types and constants](#common-types-and-constants)
- [Header reference](#header-reference)
- [Build and platform notes](#build-and-platform-notes)

## Main concepts

| Concept | API | Purpose |
|---|---|---|
| Framework | `IEBFramework` | Controls the main loop, event subscriptions, event delivery, timers, and logger access. |
| Event | `IEBFEvent` | Base class for events sent through EBF. |
| Event consumer | `IEBFEventConsumer` | Receives events through `HandleEvent()`. |
| Data event | `TEBFDataEvent<T>` | Event carrying a value of type `T`. |
| Timer event | `IEBFTimerEvent` and derived classes | Represents timer-started and timer-expired notifications. |
| Logger | `IEBFLogger` | Provides severity-based logging and configurable output channels. |

The framework API uses raw pointers for consumer registration and a
`std::shared_ptr` factory return is not provided: `IEBFramework::Create()`
returns an `IEBFramework*`. The examples wrap that pointer in a
`std::shared_ptr<IEBFramework>` to manage its lifetime.

## Quick start

The following example demonstrates the usage pattern shown by the repository's
examples: create the framework, start its event loop, subscribe a consumer,
send an event, then stop and join the loop thread.

```cpp
#include <memory>
#include <thread>

#include "IEBFramework.hpp"
#include "IEBFLogger.hpp"
#include "TEBFEvent.hpp"

EBF_DECLARE_EVENT(CPingEvent, CPingEventConsumer)

class CPingConsumer : public CPingEventConsumer {
public:
    explicit CPingConsumer(IEBFramework& framework)
        : mFramework(framework) {
        mFramework.SubscribeConsumer(this);
    }

    ~CPingConsumer() override {
        mFramework.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CPingEvent&) override {
        mFramework.Logger().Info("example") << "Ping received" << std::endl;
    }

private:
    IEBFramework& mFramework;
};

int main() {
    std::shared_ptr<IEBFramework> framework(IEBFramework::Create());
    if (!framework) {
        return 1;
    }

    std::thread eventLoop([&framework]() {
        framework->Run();
    });

    CPingConsumer consumer(*framework);
    framework->SendEvent(CPingEvent());

    framework->Exit();
    eventLoop.join();
    return 0;
}
```

The example illustrates the API shape; applications should ensure that all
registered consumers remain alive while they are subscribed and that the
framework outlives consumers that call it from their destructors.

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
| `aDefaultMainloopTimeoutMs` | Default main-loop timeout in milliseconds. |
| `aDefaultWatchdogTimeoutMs` | Default watchdog timeout in milliseconds. |
| `aDefaultSeverity` | Default logging severity. Defaults to `EEBFLogSeverityInfo`. |

**Returns:** A pointer to a newly created framework, or a null pointer if
creation fails (as handled by the implementation).

#### Main-loop management

| Method | Description | Return |
|---|---|---|
| `bool NothingToDo() const` | Reports whether the framework has nothing to process. | `bool` |
| `EEBFResult Run()` | Runs the framework main loop using its default timeout. | `EEBFResult` |
| `EEBFResult Run(uint32_t aMainloopTimeoutMs)` | Runs the main loop with the specified timeout in milliseconds. | `EEBFResult` |
| `EEBFResult Pause()` | Requests that the main loop pause. | `EEBFResult` |
| `EEBFResult Resume()` | Requests that a paused main loop resume. | `EEBFResult` |
| `EEBFResult Abort()` | Requests abortion of the current main-loop operation. | `EEBFResult` |
| `EEBFResult Exit()` | Requests framework shutdown / main-loop exit. | `EEBFResult` |

The precise scheduling and state-transition semantics are implementation
details and are not fully specified by the public header.

#### Event consumer management

```cpp
EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer);
EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer);
```

Registers or unregisters an event consumer. The consumer is passed as a
non-owning pointer; the caller is responsible for its lifetime.

#### Sending events

```cpp
void SendEvent(const IEBFEvent& aEvent);
```

Sends an event to the framework for processing. `IEBFEvent` requires a
`Clone()` implementation, allowing the framework to obtain a shared event
instance from the supplied event object.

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
| `aName` | Timer name. |
| `aTimeoutMs` | Timer timeout in milliseconds. |
| `aRepeat` | Repeat setting. `EBF_TIMER_REPEAT_INFINITY` (`-1`) is the declared constant for infinite repetition. |

`StopTimer()` stops the timer identified by name. Exact behavior for unknown
names, repeat counts, and timer replacement is determined by the implementation.

#### Logger access

```cpp
const IEBFLogger& Logger() const;
IEBFLogger& Logger();
```

Returns a reference to the framework logger, with const and mutable overloads.

## Events and consumers

Header: `IEBFEvent.hpp`

### `IEBFEvent`

Abstract base class for framework events.

Constructors are protected, so concrete event types derive from this class.

```cpp
virtual std::shared_ptr<IEBFEvent> Clone() const = 0;

const std::string& Type() const;
virtual const std::string LogType() const;
const IEBFEventConsumer* Consumer() const;
```

| Method | Description |
|---|---|
| `Clone()` | Creates and returns a shared copy of the event. Must be implemented by concrete event types. |
| `Type()` | Returns the event type string. |
| `LogType()` | Returns the event type string intended for logging; derived event classes may override it. |
| `Consumer()` | Returns the optional consumer pointer associated with the event, or `nullptr` when none was supplied. |

The event constructors accept a type string and, optionally, a pointer to an
`IEBFEventConsumer`. The consumer pointer is stored as a non-owning pointer.

### `IEBFEventConsumer`

Abstract base class for event consumers.

```cpp
explicit IEBFEventConsumer(const std::string& aType);

virtual void HandleEvent(const IEBFEvent& aEvent) = 0;

const std::string& Type() const;
virtual const std::string LogType() const;
```

| Member | Description |
|---|---|
| Constructor | Initializes the consumer's type string. |
| `HandleEvent()` | Pure virtual callback invoked by event dispatch for an event accepted by the consumer. |
| `Type()` | Returns the consumer type string. |
| `LogType()` | Returns the consumer type string for logging; derived classes can override it. |

A typical consumer subscribes itself during construction and unsubscribes during
destruction. This pattern is used in the repository examples.

## Declaring custom events

Header: `TEBFEvent.hpp`

### `TEBFDataEvent<T>`

Template base class for events carrying a payload of type `T`.

```cpp
template <typename T>
class TEBFDataEvent : public IEBFEvent {
public:
    T& Data();
    const T& Data() const;
};
```

`Data()` provides mutable and const access to the stored payload.

### `EBF_DECLARE_EVENT(EVENT, CONSUMER)`

Declares:
- an event class named `EVENT`, derived from `IEBFEvent`;
- a consumer interface named `CONSUMER`, derived from `IEBFEventConsumer`;
- a typed pure virtual callback `HandleEvent(const EVENT&)`.

Example:

```cpp
EBF_DECLARE_EVENT(CReadyEvent, CReadyEventConsumer)

class CReadyHandler : public CReadyEventConsumer {
public:
    void HandleEvent(const CReadyEvent& event) override {
        // Handle the event.
    }
};
```

The generated event has a default constructor and a constructor accepting a
pointer to its corresponding consumer interface.

### `EBF_DECLARE_DATA_EVENT(EVENT, CONSUMER, DATA)`

Declares an event carrying a payload of type `DATA`, plus its typed consumer
interface.

Example:

```cpp
EBF_DECLARE_DATA_EVENT(CMessageEvent, CMessageEventConsumer, std::string)

class CMessageHandler : public CMessageEventConsumer {
public:
    void HandleEvent(const CMessageEvent& event) override {
        const std::string& message = event.Data();
        // Process message.
    }
};
```

The generated event constructor accepts the payload by `const DATA&`. It also
provides an overload accepting the corresponding consumer pointer.

## Timer API

Header: `IEBFTimerEvent.hpp`

EBF declares event types for timer lifecycle notifications.

### `IEBFTimerEvent`

Base class for timer events, derived from `IEBFEvent`.

```cpp
const std::string LogType() const override;
const std::string& Name() const;
```

`Name()` returns the timer name. `LogType()` formats the event type and timer
name as `type(name)`.

### Timer-started event

| Type | Purpose |
|---|---|
| `IEBFTimerStartedEvent` | Abstract base for timer-started notifications. |
| `IEBFTimerStartedEventConsumer` | Typed consumer interface for timer-started notifications. |
| `CEBFTimerStartedEvent` | Concrete timer-started event. |
| `CEBFTimerStartedEventConsumer` | Consumer interface for `CEBFTimerStartedEvent`. |

`IEBFTimerStartedEvent` exposes:

```cpp
const std::chrono::system_clock::time_point& EndTime() const;
```

`EndTime()` returns the timer end time stored in the event.

`CEBFTimerStartedEvent` is constructed with a timer name and end time:

```cpp
CEBFTimerStartedEvent(
    const std::string& aName,
    const std::chrono::system_clock::time_point& aEndTime);

CEBFTimerStartedEvent(
    const std::string& aName,
    const std::chrono::system_clock::time_point& aEndTime,
    const IEBFTimerStartedEventConsumer* aConsumer);
```

A concrete consumer derives from `CEBFTimerStartedEventConsumer` and
implements:

```cpp
virtual void HandleEvent(const CEBFTimerStartedEvent& aEvent) = 0;
```

### Timer-expired event

| Type | Purpose |
|---|---|
| `IEBFTimerExpiredEvent` | Abstract base for timer-expired notifications. |
| `IEBFTimerExpiredEventConsumer` | Typed consumer interface for timer-expired notifications. |
| `CEBFTimerExpiredEvent` | Concrete timer-expired event. |
| `CEBFTimerExpiredEventConsumer` | Consumer interface for `CEBFTimerExpiredEvent`. |

`IEBFTimerExpiredEvent` exposes the same accessor:

```cpp
const std::chrono::system_clock::time_point& EndTime() const;
```

`CEBFTimerExpiredEvent` constructors accept the timer name, end time, and
optionally a pointer to an `IEBFTimerExpiredEventConsumer`.

A concrete consumer implements:

```cpp
virtual void HandleEvent(const CEBFTimerExpiredEvent& aEvent) = 0;
```

The repository's timer examples subscribe consumers and log timer-started and
timer-expired notifications. See `example/timer.cpp`.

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
| `Init()` | Base implementation marks the channel as ready and returns `EEBFResOk`. |
| `operator==()` | Compares channels by channel type in the base implementation. |
| `IsReady()` | Indicates whether the channel has been marked ready. |
| `Type()` | Returns the channel type. |
| `Out()` | Writes the supplied string to the channel; implemented by derived classes. |

### `IEBFLogger`

Abstract logger interface derived from `std::ostream`.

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
The supported combinations depend on the concrete logger implementation.

#### Severity configuration

```cpp
virtual EEBFResult SetComponentSeverity(
    char const* aComponent,
    EEBFLogSeverity aSeverity) = 0;
```

Sets the minimum logging severity for the named component, as implemented by
the concrete logger.

#### Formatted logging

```cpp
EEBFResult Log(char const* aFormat, ...);

EEBFResult Log(
    char const* aComponent,
    EEBFLogSeverity aSeverity,
    char const* aFormat, ...);
```

The first overload logs a formatted message. The second additionally specifies
a component and severity.

Severity-specific methods are also available:

```cpp
EEBFResult LogTrace(const char* aComponent, const char* aFormat, ...);
EEBFResult LogDebug(const char* aComponent, const char* aFormat, ...);
EEBFResult LogInfo(const char* aComponent, const char* aFormat, ...);
EEBFResult LogWarning(const char* aComponent, const char* aFormat, ...);
EEBFResult LogError(const char* aComponent, const char* aFormat, ...);
EEBFResult LogPanic(const char* aComponent, const char* aFormat, ...);
```

Each accepts a component name and a printf-style format string followed by
format arguments.

#### Stream-style logging

```cpp
std::ostream& Trace(const char* aComponent);
std::ostream& Debug(const char* aComponent);
std::ostream& Info(const char* aComponent);
std::ostream& Warning(const char* aComponent);
std::ostream& Error(const char* aComponent);
std::ostream& Panic(const char* aComponent);
```

These methods return an output stream for composing a message with the standard
C++ stream operators.

Example:

```cpp
framework->Logger().Info("my-component")
    << "Connected; session = " << sessionId << std::endl;
```

### Logging macros

The header defines convenience macros that prepend the current function name
using `PRETTY_FUNCTION`:

| Macro | Severity / behavior |
|---|---|
| `TRACE_FUNC(ebf, comp)` | Writes the current function name at trace level. |
| `LOG_TRACE(ebf, comp, fmt, ...)` | Formatted trace message. |
| `LOG_DEBUG(ebf, comp, fmt, ...)` | Formatted debug message. |
| `LOG_INFO(ebf, comp, fmt, ...)` | Formatted informational message. |
| `LOG_WARNING(ebf, comp, fmt, ...)` | Formatted warning message. |
| `LOG_ERROR(ebf, comp, fmt, ...)` | Formatted error message. |
| `LOG_PANIC(ebf, comp, fmt, ...)` | Formatted panic message. |
| `LOG_*_NA(ebf, comp, fmt)` | Variant for a message without additional format arguments. |

Example:

```cpp
LOG_INFO((*framework), "my-component", "Started: %s", name);
```

## Common types and constants

Header: `EBFGeneral.hpp`

### `EEBFResult`

Result codes declared by EBF:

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
| `EEBFResNoMemory` | Memory allocation failed / memory unavailable. |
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
| `EEEBFLogChannelCustomOffset` | Starting offset declared for custom channel values (`0x100`) |

### Constants

| Constant | Value / meaning |
|---|---|
| `EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN` | `0`; documented by its name as process-all-then-return mode. |
| `EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN` | `1`; documented by its name as process-one-then-return mode. |
| `EBF_MAINLOOP_TIMEOUT_INFINITE` | `UINT32_MAX`; infinite main-loop timeout. |
| `EBF_TIMER_REPEAT_INFINITY` | `-1`; infinite timer repetition. |
| `EBF_NO_WATCHDOG` | `0`; disables the watchdog timeout. |

The two `EBF_MAINLOOP_PROCESS_*` constants are declared in the public header;
their exact use is not exposed by the `IEBFramework` interface.

## Header reference

| Header | Public declarations |
|---|---|
| `EBFGeneral.hpp` | Result, logging severity and channel enums; framework constants. |
| `IEBFEvent.hpp` | `IEBFEvent`, `IEBFEventConsumer`. |
| `IEBFramework.hpp` | `IEBFramework` factory and framework interface. |
| `TEBFEvent.hpp` | `TEBFDataEvent<T>`, `EBF_DECLARE_EVENT`, `EBF_DECLARE_DATA_EVENT`. |
| `IEBFTimerEvent.hpp` | Timer event and timer consumer interfaces; concrete started/expired event types. |
| `IEBFLogger.hpp` | `IEBFLogger`, `IEBFLogChannel`, logging macros. |

## Build and platform notes

The supplied `CMakeLists.txt` builds a shared library named `ebf`, includes
headers from `inc/`, compiles the implementation in `src/`, and adds the
`example/` subdirectory. It sets the C++ language mode to `-std=c++0x` and
links `pthread` and `stdc++`.

## License

The repository includes a `LICENSE` file. Refer to that file for the applicable
license terms.
