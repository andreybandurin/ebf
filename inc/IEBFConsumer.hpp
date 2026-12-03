/******************************************************************************
 * IEBFConsumer.hpp - Abstract interface for EBF events consumer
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

#ifndef IEBFCONSUMER_HPP_
#define IEBFCONSUMER_HPP_

#include <memory>

class IEBFEvent;

class IEBFEventConsumer {
public:
    IEBFEventConsumer() {}
    virtual ~IEBFEventConsumer() {}

    IEBFEventConsumer(IEBFEventConsumer const&) = default;
    IEBFEventConsumer(IEBFEventConsumer&&) = default;
    IEBFEventConsumer& operator=(IEBFEventConsumer const&) { return *this; }
    IEBFEventConsumer& operator=(IEBFEventConsumer&&) { return *this; }

    virtual void HandleEvent(const IEBFEvent&) = 0;
    virtual const std::string& Type() const = 0;
};

#endif /* IEBFCONSUMER_HPP_ */
