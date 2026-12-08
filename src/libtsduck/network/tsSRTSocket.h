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
//!  Secure Reliable Transport (SRT) Socket.
//!
//----------------------------------------------------------------------------

#pragma once
#include <functional>
#include "tsReporterBase.h"
#include "tsSRTArgs.h"
#include "tsIPSocketAddress.h"
#include "tsUString.h"
#include "tsReport.h"

namespace ts {
    //!
    //! Snapshot of SRT socket statistics, as produced by one call to @c srt_bstats().
    //! This structure contains plain integer and floating point values only,
    //! no libsrt type, so that it can be used in code which is compiled without libsrt.
    //! Values which are not supported by the version of libsrt which was used
    //! at compile time are left to zero.
    //! @see SRTSocket::setStatsCallback()
    //!
    struct TSDUCKDLL SRTSocketStats
    {
        //!
        //! Receive statistics, cumulative counters since the socket was opened.
        //!
        struct ReceiveTotal
        {
            int64_t elapsed_ms = 0;                 //!< Elapsed time in milliseconds since socket open.
            int64_t bytes = 0;                      //!< Total number of received bytes.
            int64_t packets = 0;                    //!< Total number of received packets.
            int64_t lost_packets = 0;               //!< Total number of lost packets, before filtering.
            int64_t dropped_packets = 0;            //!< Total number of dropped packets, before decryption.
            int64_t sent_ack_packets = 0;           //!< Total number of ACK packets sent by the receiver.
            int64_t sent_nak_packets = 0;           //!< Total number of NAK packets sent by the receiver.
            int64_t undecrypted_packets = 0;        //!< Total number of undecryptable packets.
            int64_t loss_bytes = 0;                 //!< Total number of bytes lost.
            int64_t drop_bytes = 0;                 //!< Total number of bytes dropped.
            int64_t undecrypted_bytes = 0;          //!< Total number of undecryptable bytes.
            int64_t filter_extra_packets = 0;       //!< Total number of extra packets added by the filter (libsrt 1.4.0).
            int64_t filter_recovered_packets = 0;   //!< Total number of packets recovered by the filter (libsrt 1.4.0).
            int64_t filter_not_recovered_packets = 0; //!< Total number of packets not recovered by the filter (libsrt 1.4.0).
            int64_t unique_packets = 0;             //!< Total number of unique received packets (libsrt 1.4.2).
            int64_t unique_bytes = 0;               //!< Total number of unique received bytes (libsrt 1.4.2).
        };

        //!
        //! Receive statistics for the last statistics interval.
        //!
        struct ReceiveInterval
        {
            double  rate_mbps = 0.0;                //!< Average receive rate in Mbps during the interval.
            int64_t bytes = 0;                      //!< Number of received bytes during the interval.
            int64_t packets = 0;                    //!< Number of received packets during the interval.
            int64_t lost_packets = 0;               //!< Number of lost packets during the interval, before filtering.
            int64_t dropped_packets = 0;            //!< Number of dropped packets during the interval, before decryption.
            int64_t retransmitted_packets = 0;      //!< Number of retransmitted packets received during the interval.
            int64_t sent_ack_packets = 0;           //!< Number of ACK packets sent by the receiver during the interval.
            int64_t sent_nak_packets = 0;           //!< Number of NAK packets sent by the receiver during the interval.
            int64_t reorder_distance_packets = 0;   //!< Maximum distance (in packets) between two successive lost packets.
            int64_t ignored_late_packets = 0;       //!< Number of packets which arrived too late and were ignored.
            int64_t undecrypted_packets = 0;        //!< Number of undecryptable packets during the interval.
            int64_t loss_bytes = 0;                 //!< Number of bytes lost during the interval.
            int64_t drop_bytes = 0;                 //!< Number of bytes dropped during the interval.
            int64_t undecrypted_bytes = 0;          //!< Number of undecryptable bytes during the interval.
            int64_t filter_extra_packets = 0;       //!< Number of extra packets added by the filter (libsrt 1.4.0).
            int64_t filter_recovered_packets = 0;   //!< Number of packets recovered by the filter (libsrt 1.4.0).
            int64_t filter_not_recovered_packets = 0; //!< Number of packets not recovered by the filter (libsrt 1.4.0).
            int64_t unique_packets = 0;             //!< Number of unique received packets (libsrt 1.4.2).
            int64_t unique_bytes = 0;               //!< Number of unique received bytes (libsrt 1.4.2).
        };

        //!
        //! Instantaneous receive statistics (values at the time the statistics were collected).
        //!
        struct ReceiveInstant
        {
            int64_t delivery_delay_ms = 0;          //!< Timestamp-based buffer delay in milliseconds.
            int64_t avail_buffer_bytes = 0;         //!< Available space in the receiver application buffer in bytes.
            int64_t buffer_ack_packets = 0;         //!< Number of acknowledged packets in the receiver buffer.
            int64_t buffer_ack_bytes = 0;           //!< Size of acknowledged data in the receiver buffer in bytes.
            int64_t buffer_ack_ms = 0;              //!< Time span of acknowledged data in the receiver buffer in milliseconds.
            double  avg_belated_ms = 0.0;           //!< Average time by which late packets were late in milliseconds.
            int64_t mss_bytes = 0;                  //!< Maximum Segment Size in bytes.
            int64_t reorder_tolerance_packets = 0;  //!< Current dynamic reorder tolerance in packets (libsrt 1.4.1).
        };

        //!
        //! Send statistics, cumulative counters since the socket was opened.
        //!
        struct SendTotal
        {
            int64_t elapsed_ms = 0;                 //!< Elapsed time in milliseconds since socket open.
            int64_t bytes = 0;                      //!< Total number of sent bytes.
            int64_t packets = 0;                    //!< Total number of sent packets.
            int64_t retransmit_packets = 0;         //!< Total number of retransmitted packets.
            int64_t lost_packets = 0;               //!< Total number of lost packets, as declared by the receiver.
            int64_t dropped_packets = 0;            //!< Total number of dropped packets, before sending.
            int64_t received_ack_packets = 0;       //!< Total number of ACK packets received from the receiver.
            int64_t received_nak_packets = 0;       //!< Total number of NAK packets received from the receiver.
            int64_t send_duration_us = 0;           //!< Total time spent in @c srt_send() calls in microseconds.
            int64_t retransmit_bytes = 0;           //!< Total number of retransmitted bytes.
            int64_t drop_bytes = 0;                 //!< Total number of dropped bytes, before sending.
            int64_t filter_extra_packets = 0;       //!< Total number of extra packets added by the filter (libsrt 1.4.0).
            int64_t unique_packets = 0;             //!< Total number of unique sent packets (libsrt 1.4.2).
            int64_t unique_bytes = 0;               //!< Total number of unique sent bytes (libsrt 1.4.2).
        };

        //!
        //! Send statistics for the last statistics interval.
        //!
        struct SendInterval
        {
            int64_t bytes = 0;                      //!< Number of sent bytes during the interval.
            int64_t packets = 0;                    //!< Number of sent packets during the interval.
            int64_t retransmit_packets = 0;         //!< Number of retransmitted packets during the interval.
            int64_t lost_packets = 0;               //!< Number of lost packets during the interval, as declared by the receiver.
            int64_t dropped_packets = 0;            //!< Number of dropped packets during the interval, before sending.
            int64_t received_ack_packets = 0;       //!< Number of ACK packets received from the receiver during the interval.
            int64_t received_nak_packets = 0;       //!< Number of NAK packets received from the receiver during the interval.
            double  rate_mbps = 0.0;                //!< Average send rate in Mbps during the interval.
            int64_t send_duration_us = 0;           //!< Time spent in @c srt_send() calls during the interval in microseconds.
            int64_t drop_bytes = 0;                 //!< Number of dropped bytes during the interval, before sending.
            int64_t retransmit_bytes = 0;           //!< Number of retransmitted bytes during the interval.
            int64_t filter_extra_packets = 0;       //!< Number of extra packets added by the filter (libsrt 1.4.0).
            int64_t unique_packets = 0;             //!< Number of unique sent packets (libsrt 1.4.2).
            int64_t unique_bytes = 0;               //!< Number of unique sent bytes (libsrt 1.4.2).
        };

        //!
        //! Instantaneous send statistics (values at the time the statistics were collected).
        //!
        struct SendInstant
        {
            int64_t delivery_delay_ms = 0;          //!< Timestamp-based buffer delay in milliseconds.
            int64_t send_period_us = 0;             //!< Current packet sending period in microseconds.
            int64_t flow_window_packets = 0;        //!< Flow window size in packets.
            int64_t congestion_window_packets = 0;  //!< Congestion window size in packets.
            int64_t in_flight_packets = 0;          //!< Number of packets in flight (sent but not acknowledged).
            double  estimated_link_bandwidth_mbps = 0.0; //!< Estimated link bandwidth in Mbps.
            int64_t avail_buffer_bytes = 0;         //!< Available space in the sender application buffer in bytes.
            double  max_bandwidth_mbps = 0.0;       //!< Configured maximum bandwidth in Mbps.
            int64_t mss_bytes = 0;                  //!< Maximum Segment Size in bytes.
            int64_t snd_buffer_packets = 0;         //!< Number of packets waiting in the sender buffer.
            int64_t snd_buffer_bytes = 0;           //!< Size of data waiting in the sender buffer in bytes.
            int64_t snd_buffer_ms = 0;              //!< Time span of data waiting in the sender buffer in milliseconds.
        };

        ReceiveTotal   receive_total {};            //!< Receive statistics, total since socket open.
        ReceiveInterval receive_interval {};        //!< Receive statistics for the last interval.
        ReceiveInstant receive_instant {};          //!< Instantaneous receive statistics.
        SendTotal      send_total {};               //!< Send statistics, total since socket open.
        SendInterval   send_interval {};            //!< Send statistics for the last interval.
        SendInstant    send_instant {};             //!< Instantaneous send statistics.
        double         rtt_ms = 0.0;                //!< Round-trip transmission time in milliseconds.
    };

    //!
    //! Secure Reliable Transport (SRT) Socket.
    //! If the libsrt is not available during compilation of this class, all methods will fail with an error status.
    //! @see https://github.com/Haivision/srt
    //! @see https://github.com/Robotweax/srt
    //! @see https://www.srtalliance.org/
    //! @ingroup libtsduck net
    //!
    class TSDUCKDLL SRTSocket: public ReporterBase
    {
        TS_NOBUILD_NOCOPY(SRTSocket);
    public:
        //!
        //! Constructor.
        //! @param [in] report Where to report errors. The @a report object must remain valid as long as this object
        //! exists or setReport() is used with another Report object. If @a report is null, log messages are discarded.
        //!
        explicit SRTSocket(Report* report);

        //!
        //! Destructor.
        //!
        virtual ~SRTSocket() override;

        //!
        //! Access the SRT options to modify them.
        //! All options must be set before opening the socket.
        //! @return A reference to the SRT options.
        //!
        SRTArgs& args() { return _args; }

        //!
        //! Access the SRT options to read them.
        //! @return A constant reference to the SRT options.
        //!
        const SRTArgs& args() const { return _args; }

        //!
        //! Check if the SRT socket is open.
        //! @return True if the socket is open, false otherwise.
        //!
        bool isOpen() const;

        //!
        //! Open the socket using parameters from the command line.
        //! @return True on success, false on error.
        //!
        bool open()
        {
            return open(SRTSocketMode::DEFAULT, IPSocketAddress(), IPSocketAddress());
        }

        //!
        //! Open the socket.
        //! @param [in] mode SRT socket mode. If set to DEFAULT, the mode must have been specified in the SRT options.
        //! @param [in] local Local socket address. Ignored in DEFAULT mode. Optional local IP address used in CALLER mode.
        //! @param [in] remote Remote socket address. Ignored in DEFAULT and LISTENER modes.
        //! @return True on success, false on error.
        //!
        bool open(SRTSocketMode mode, const IPSocketAddress& local, const IPSocketAddress& remote);

        //!
        //! Close the socket.
        //! @param [in] silent If true, do not report errors through the logger. This is typically useful when the socket
        //! is in some error condition and closing it is necessary although it may generate additional meaningless errors.
        //! @return True on success, false on error.
        //!
        bool close(bool silent = false);

        //!
        //! Get the socket peers, local and remote.
        //! @param [out] local Local socket address.
        //! @param [out] remote Remote socket address.
        //! @return True on success, false on error.
        //!
        bool getPeers(IPSocketAddress& local, IPSocketAddress& remote);

        //!
        //! Send a message to the default destination address and port.
        //! @param [in] data Address of the message to send.
        //! @param [in] size Size in bytes of the message to send.
        //! @return True on success, false on error.
        //!
        bool send(const void* data, size_t size);

        //!
        //! Receive a message.
        //! @param [out] data Address of the buffer for the received message.
        //! @param [in] max_size Size in bytes of the reception buffer.
        //! @param [out] ret_size Size in bytes of the received message. Will never be larger than @a max_size.
        //! @return True on success, false on error.
        //!
        bool receive(void* data, size_t max_size, size_t& ret_size);

        //!
        //! Receive a message with timestamp.
        //! @param [out] data Address of the buffer for the received message.
        //! @param [in] max_size Size in bytes of the reception buffer.
        //! @param [out] ret_size Size in bytes of the received message. Will never be larger than @a max_size.
        //! @param [out] timestamp Source timestamp in micro-seconds, negative if not available.
        //! @return True on success, false on error.
        //!
        bool receive(void* data, size_t max_size, size_t& ret_size, cn::microseconds& timestamp);

        //!
        //! Get the total number of sent bytes since the socket was opened.
        //! @return The total number of sent bytes since the socket was opened.
        //!
        size_t totalSentBytes() const;

        //!
        //! Get the total number of received bytes since the socket was opened.
        //! @return The total number of received bytes since the socket was opened.
        //!
        size_t totalReceivedBytes() const;

        //!
        //! Check if the connection was disconnected by the peer.
        //! This can be used after a send/receive error to differentiate between "end of session" and actual error.
        //! @return True if the connection was closed by the peer.
        //!
        bool peerDisconnected() const;

        //!
        //! Get statistics about the socket and report them.
        //! @param [in] mode Type of statistics to report (or'ing bitmask values is allowed).
        //! @return True on success, false on error.
        //!
        bool reportStatistics(SRTStatMode mode = SRTStatMode::ALL);

        //!
        //! Type of the callback which is invoked each time socket statistics are collected.
        //! @see SRTSocket::setStatsCallback()
        //!
        using StatsCallback = std::function<void(const SRTSocketStats&)>;

        //!
        //! Set a callback which is invoked each time statistics are collected by
        //! reportStatistics(), i.e. at each --statistics-interval and on socket close
        //! when --final-statistics is used.
        //! The callback is invoked from the thread which sends or receives data or
        //! which closes the socket. It must be fast and thread-safe.
        //! The statistics are collected only once per interval, whatever the number
        //! of consumers (log, JSON lines, callback).
        //! @param [in] callback The callback function or nullptr to cancel a previously set callback.
        //!
        void setStatsCallback(const StatsCallback& callback) { _stats_callback = callback; }

        //!
        //! Get SRT option.
        //! @param [in] opt_name Option name as enumeration. The possible values for @a opt_name are given
        //! by the enumeration type SRT_SOCKOPT in libsrt. The profile of this method uses "int" to remain
        //! portable in the absence of libsrt, but the actual values come from SRT_SOCKOPT in libsrt.
        //! @param [in] opt_name_str Option name as ASCII string.
        //! @param [out] optval Address of returned value.
        //! @param [in,out] optlen Size of returned buffer (input), updated to size of returned value.
        //! @return True on success, false on error.
        //!
        bool getSockOpt(int opt_name, const char* opt_name_str, void* optval, int& optlen) const;

        //!
        //! Get the underlying SRT socket handle (use with care).
        //! This method is reserved for low-level operations and should not be used by normal applications.
        //! @return The underlying SRT socket handle.
        //!
        int getSocket() const;

        //!
        //! Get the version of the SRT library.
        //! @return A string describing the SRT library version (or the lack of SRT support).
        //!
        static UString GetLibraryVersion();

    private:
        // SRT options are externalized.
        SRTArgs _args {};

        // Optional application callback for collected statistics.
        StatsCallback _stats_callback {};

        // The actual implementation is private to the body of the class.
        class Guts;
        std::unique_ptr<Guts> _guts {};
    };
}
