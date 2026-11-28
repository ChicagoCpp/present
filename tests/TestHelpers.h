#pragma once

#include <QCoreApplication>
#include <QDeadlineTimer>

#include <chrono>

namespace present::test {

/// Pumps the Qt event loop until `predicate()` is true or `timeout` passes.
/// Use for asynchronous Qt behaviour (sockets, queued signals) in tests.
template <typename Predicate>
bool waitFor(Predicate predicate, std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
    QDeadlineTimer deadline(timeout);
    while (!predicate()) {
        if (deadline.hasExpired()) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

} // namespace present::test
