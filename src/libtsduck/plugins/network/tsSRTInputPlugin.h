//----------------------------------------------------------------------------
//
// TSDuck - The MPEG Transport Stream Toolkit
// Copyright (c) 2020-2026, Lola Delannoy
// Copyright (c) 2026, Pedro Caetano
// BSD-2-Clause license, see LICENSE.txt file or https://tsduck.io/license
//
//----------------------------------------------------------------------------
//!
//!  @file
//!  Secure Reliable Transport (SRT) input plugin for tsp.
//!
//----------------------------------------------------------------------------

#pragma once
#include "tsAbstractDatagramInputPlugin.h"
#include "tsSRTSocket.h"
#include "tsInfluxArgs.h"
#include "tsInfluxSender.h"

namespace ts {
    //!
    //! Secure Reliable Transport (SRT) input plugin for tsp.
    //! @ingroup libtsduck plugin
    //!
    class TSDUCKDLL SRTInputPlugin: public AbstractDatagramInputPlugin
    {
        TS_PLUGIN_CONSTRUCTORS(SRTInputPlugin);
    public:
        // Implementation of plugin API.
        virtual bool getOptions() override;
        virtual bool start() override;
        virtual bool stop() override;
        virtual bool abortInput() override;

    protected:
        // Implementation of AbstractDatagramInputPlugin.
        virtual bool receiveDatagram(uint8_t* buffer, size_t buffer_size, size_t& ret_size, cn::microseconds& timestamp, TimeSource& timesource) override;

    private:
        bool             _multiple = false;    // Accept multiple (sequential) connections.
        cn::milliseconds _restart_delay {};    // If _multiple, wait before reconnecting.

        // InfluxDB export of SRT connection statistics.
        // These members must be declared before _sock: members are destroyed in reverse
        // order of declaration and the destruction of _sock calls close() which may
        // invoke the statistics callback and send through _influx_server.
        bool         _influx_stats = false;    // Send SRT connection statistics to InfluxDB.
        InfluxArgs   _influx_args {true, false};
        InfluxSender _influx_server {this};
        bool         _reconnecting = false;    // Internal reconnect: keep _influx_server alive.
        SRTSocket    _sock {this};             // Incoming SRT socket.

        // Build and send one InfluxDB request from a snapshot of socket statistics.
        void sendInfluxStats(const SRTSocketStats& stats);
    };
}
