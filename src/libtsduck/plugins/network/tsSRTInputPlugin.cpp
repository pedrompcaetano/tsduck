//----------------------------------------------------------------------------
//
// TSDuck - The MPEG Transport Stream Toolkit
// Copyright (c) 2020-2026, Lola Delannoy
// Copyright (c) 2026, Pedro Caetano
// BSD-2-Clause license, see LICENSE.txt file or https://tsduck.io/license
//
//----------------------------------------------------------------------------

#include "tsSRTInputPlugin.h"
#include "tsPluginRepository.h"
#include "tsIPProtocols.h"
#include "tsInfluxRequest.h"

#if !defined(TS_NO_SRT)
TS_REGISTER_INPUT_PLUGIN(u"srt", ts::SRTInputPlugin);
#endif


//----------------------------------------------------------------------------
// Input constructor
//----------------------------------------------------------------------------

ts::SRTInputPlugin::SRTInputPlugin(TSP* tsp_) :
    AbstractDatagramInputPlugin(tsp_, IP_MAX_PACKET_SIZE,
                                u"Receive TS packets from Secure Reliable Transport (SRT)", u"[options] [URL]",
                                u"srt", u"SRT source time stamp",
                                TSDatagramInputOptions::REAL_TIME | TSDatagramInputOptions::ALLOW_RS204)
{
    _sock.args().defineArgs(*this);

    option(u"influx-stats");
    help(u"influx-stats",
         u"Periodically send SRT connection statistics (round-trip time, packet loss, "
         u"buffers, etc.) to an InfluxDB server, as specified in the --influx-* options. "
         u"Statistics are sent for each --statistics-interval (default: 10 seconds) "
         u"and when the connection closes.");

    _influx_args.defineArgs(*this);

    option(u"multiple", 'm');
    help(u"multiple", u"When the sender peer disconnects, wait for another one and continue.");

    option<cn::milliseconds>(u"restart-delay");
    help(u"restart-delay", u"With --multiple, wait the specified delay before restarting.");
}


//----------------------------------------------------------------------------
// Input command line options method
//----------------------------------------------------------------------------

bool ts::SRTInputPlugin::getOptions()
{
    _sock.args().reset();
    _sock.args().sender = false;  // input plugin -> receiver

    _multiple = present(u"multiple");
    getChronoValue(_restart_delay, u"restart-delay");

    // Get command line arguments for superclass and socket.
    bool success = AbstractDatagramInputPlugin::getOptions() && _sock.args().loadArgs(duck, *this);

    // InfluxDB export of SRT connection statistics.
    _influx_stats = present(u"influx-stats");
    if (success) {
        success = _influx_args.loadArgs(*this, _influx_stats);
    }
    if (success && _influx_stats) {
        if (_sock.args().stats_interval <= cn::milliseconds::zero()) {
            // Statistics must be periodically collected for the metrics to be sent.
            _sock.args().stats_interval = cn::milliseconds(10000);
            // Note: final_stats was computed by SRTArgs::loadArgs() before this
            // default, so it must be set explicitly here.
            _sock.args().final_stats = true;
        }
        // Interval statistics are reset at each report, avoiding cumulative
        // counters which would be misinterpreted as instantaneous values.
        _sock.args().stats_mode |= SRTStatMode::INTERVAL;
    }
    return success;
}


//----------------------------------------------------------------------------
// Input start method
//----------------------------------------------------------------------------

bool ts::SRTInputPlugin::start()
{
    _sock.args().displayURL(*this, u"starting ");

    // Initialize superclass and UDP socket.
    bool success = AbstractDatagramInputPlugin::start() && _sock.open();

    if (success) {
        IPSocketAddress local, remote;
        if (_sock.getPeers(local, remote)) {
            verbose(u"connected from %s (local: %s)", remote, local);
        }

        // Send SRT connection statistics to InfluxDB.
        // The callback is invoked for each statistics report, from the thread
        // which receives packets or from the thread which closes the socket.
        // On internal reconnect with --multiple, the sender thread is kept
        // alive and the callback remains registered, only the socket restarts.
        if (_influx_stats) {
            _sock.setStatsCallback([this] (const SRTSocketStats& snap) { sendInfluxStats(snap); });
            if (!_reconnecting) {
                success = _influx_server.start(_influx_args);
                if (!success) {
                    error(u"error starting InfluxDB metrics thread");
                    _sock.close();
                }
            }
        }
    }
    return success;
}


//----------------------------------------------------------------------------
// Input stop method
//----------------------------------------------------------------------------

bool ts::SRTInputPlugin::stop()
{
    // Close the socket first: it may enqueue final statistics.
    // Then stop the InfluxDB sender so that final statistics are flushed.
    _sock.close();
    AbstractDatagramInputPlugin::stop();
    if (!_reconnecting) {
        _influx_server.stop();
    }
    return true;
}


//----------------------------------------------------------------------------
// Input abort method
//----------------------------------------------------------------------------

bool ts::SRTInputPlugin::abortInput()
{
    _sock.close();
    return true;
}


//----------------------------------------------------------------------------
// Datagram reception method.
//----------------------------------------------------------------------------

bool ts::SRTInputPlugin::receiveDatagram(uint8_t* buffer, size_t buffer_size, size_t& ret_size, cn::microseconds& timestamp, TimeSource& timesource)
{
    timesource = TimeSource::SRT;

    // Loop on restart with multiple sessions.
    for (;;) {
        // Receive packets.
        if (_sock.receive(buffer, buffer_size, ret_size, timestamp)) {
            return true;
        }
        // Receive error.
        if (!_sock.peerDisconnected()) {
            // Actual error, not a clean disconnection from the sender, do not retry, even with --multiple.
            return false;
        }
        verbose(u"sender disconnected%s", _multiple ? u", waiting for another one" : u"");
        if (!_multiple) {
            // No multiple sessions, terminate here.
            return false;
        }
        // Multiple sessions, close socket and re-open to acquire another receiver.
        // The InfluxDB sender thread, if any, remains alive across the reconnection.
        _reconnecting = true;
        stop();
        if (_restart_delay > cn::milliseconds::zero()) {
            std::this_thread::sleep_for(_restart_delay);
        }
        const bool restarted = start();
        _reconnecting = false;
        if (!restarted) {
            return false;
        }
    }
}


//----------------------------------------------------------------------------
// Build and send one InfluxDB request from a snapshot of socket statistics.
//----------------------------------------------------------------------------

void ts::SRTInputPlugin::sendInfluxStats(const SRTSocketStats& stats)
{
    // Build data to post. Use a shared pointer to send to the message queue.
    auto req = std::make_shared<InfluxRequest>(this, _influx_args);
    req->start(Time::CurrentUTC());

    // Measurement "srt", tagged with "scope" and "type".
    // Additional tags (such as "node") come from the --influx-tag options.
    // The input plugin is always a receiver: send-side counters are all zero
    // and are not reported.

    // Receive statistics, total since socket open.
    {
        UString fields;
        fields.format(u"elapsed_ms=%d", stats.receive_total.elapsed_ms);
        fields.format(u",bytes=%d", stats.receive_total.bytes);
        fields.format(u",packets=%d", stats.receive_total.packets);
        fields.format(u",lost_packets=%d", stats.receive_total.lost_packets);
        fields.format(u",dropped_packets=%d", stats.receive_total.dropped_packets);
        fields.format(u",sent_ack_packets=%d", stats.receive_total.sent_ack_packets);
        fields.format(u",sent_nak_packets=%d", stats.receive_total.sent_nak_packets);
        fields.format(u",undecrypted_packets=%d", stats.receive_total.undecrypted_packets);
        fields.format(u",loss_bytes=%d", stats.receive_total.loss_bytes);
        fields.format(u",drop_bytes=%d", stats.receive_total.drop_bytes);
        fields.format(u",undecrypted_bytes=%d", stats.receive_total.undecrypted_bytes);
        fields.format(u",filter_extra_packets=%d", stats.receive_total.filter_extra_packets);
        fields.format(u",filter_recovered_packets=%d", stats.receive_total.filter_recovered_packets);
        fields.format(u",filter_not_recovered_packets=%d", stats.receive_total.filter_not_recovered_packets);
        fields.format(u",unique_packets=%d", stats.receive_total.unique_packets);
        fields.format(u",unique_bytes=%d", stats.receive_total.unique_bytes);
        req->add(u"srt", u"scope=receive,type=total", fields);
    }

    // Receive statistics, for the last interval.
    {
        UString fields;
        fields.format(u"rate_mbps=%f", stats.receive_interval.rate_mbps);
        fields.format(u",bytes=%d", stats.receive_interval.bytes);
        fields.format(u",packets=%d", stats.receive_interval.packets);
        fields.format(u",lost_packets=%d", stats.receive_interval.lost_packets);
        fields.format(u",dropped_packets=%d", stats.receive_interval.dropped_packets);
        fields.format(u",retransmitted_packets=%d", stats.receive_interval.retransmitted_packets);
        fields.format(u",sent_ack_packets=%d", stats.receive_interval.sent_ack_packets);
        fields.format(u",sent_nak_packets=%d", stats.receive_interval.sent_nak_packets);
        fields.format(u",reorder_distance_packets=%d", stats.receive_interval.reorder_distance_packets);
        fields.format(u",ignored_late_packets=%d", stats.receive_interval.ignored_late_packets);
        fields.format(u",undecrypted_packets=%d", stats.receive_interval.undecrypted_packets);
        fields.format(u",loss_bytes=%d", stats.receive_interval.loss_bytes);
        fields.format(u",drop_bytes=%d", stats.receive_interval.drop_bytes);
        fields.format(u",undecrypted_bytes=%d", stats.receive_interval.undecrypted_bytes);
        fields.format(u",filter_extra_packets=%d", stats.receive_interval.filter_extra_packets);
        fields.format(u",filter_recovered_packets=%d", stats.receive_interval.filter_recovered_packets);
        fields.format(u",filter_not_recovered_packets=%d", stats.receive_interval.filter_not_recovered_packets);
        fields.format(u",unique_packets=%d", stats.receive_interval.unique_packets);
        fields.format(u",unique_bytes=%d", stats.receive_interval.unique_bytes);
        req->add(u"srt", u"scope=receive,type=interval", fields);
    }

    // Instantaneous receive statistics.
    {
        UString fields;
        fields.format(u"delivery_delay_ms=%d", stats.receive_instant.delivery_delay_ms);
        fields.format(u",avail_buffer_bytes=%d", stats.receive_instant.avail_buffer_bytes);
        fields.format(u",buffer_ack_packets=%d", stats.receive_instant.buffer_ack_packets);
        fields.format(u",buffer_ack_bytes=%d", stats.receive_instant.buffer_ack_bytes);
        fields.format(u",buffer_ack_ms=%d", stats.receive_instant.buffer_ack_ms);
        fields.format(u",avg_belated_ms=%f", stats.receive_instant.avg_belated_ms);
        fields.format(u",mss_bytes=%d", stats.receive_instant.mss_bytes);
        fields.format(u",reorder_tolerance_packets=%d", stats.receive_instant.reorder_tolerance_packets);
        req->add(u"srt", u"scope=receive,type=instant", fields);
    }

    // Global instantaneous statistics.
    {
        UString fields;
        fields.format(u"rtt_ms=%f", stats.rtt_ms);
        req->add(u"srt", u"scope=global,type=instant", fields);
    }

    // Send the data to the outgoing thread.
    _influx_server.send(req);
}
