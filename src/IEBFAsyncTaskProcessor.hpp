/******************************************************************************
 * IEBFAsyncTaskProcessor.hpp - EBF Async task processing interface class
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://gnu.org>.
 *****************************************************************************/

#ifndef IEBFASYNCTASKPROCESSOR_HPP
#define IEBFASYNCTASKPROCESSOR_HPP

#include <memory>

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFrameworkInternal;
class IEBFAsyncTask;

class IEBFAsyncTaskProcessor {
protected:
    IEBFAsyncTaskProcessor(IEBFrameworkInternal& aEBF) : mEBF(aEBF) {}

public:
    static IEBFAsyncTaskProcessor* Create(IEBFrameworkInternal& aEBF);
    IEBFAsyncTaskProcessor(const IEBFAsyncTaskProcessor&) = delete;
    IEBFAsyncTaskProcessor(IEBFAsyncTaskProcessor&&) = delete;
    virtual ~IEBFAsyncTaskProcessor() = default;

    IEBFAsyncTaskProcessor& operator=(const IEBFAsyncTaskProcessor&) = delete;
    IEBFAsyncTaskProcessor& operator=(IEBFAsyncTaskProcessor&&) = delete;

    virtual EEBFResult ExecAsyncTask(
        const std::shared_ptr<IEBFAsyncTask>& aTask) = 0;
    virtual void WaitForDetachedTasks() {}

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif  // IEBFASYNCTASKPROCESSOR_HPP
