/**
 * @file src/video_session_links.h
 * @brief State a stream session shares with its capture and encoding threads.
 */
#pragma once

// standard includes
#include <atomic>
#include <chrono>
#include <optional>

namespace video {
  /**
   * @brief Adaptive bitrate: what a session shares with its encoding loop.
   *
   * Owned by the session. The control thread asks for a rate, the encoding
   * loop applies it and publishes what is in effect, and the broadcast
   * thread paces by that. The session's setup config is never written after
   * the session starts.
   */
  struct bitrate_link_t {
    /// Shortest time an encoder runs before a recommendation restarts it.
    /// Each restart costs a keyframe and the time to open a new encoder.
    static constexpr std::chrono::seconds RESTART_INTERVAL {2};

    /// The encoder bitrate the client's latest recommendation asks for, in
    /// kbps; 0 when none is pending. Latest-wins.
    std::atomic<int> requested_kbps {0};
    /// The encoder bitrate in effect, in kbps: the setup rate until an
    /// encoder opens at a recommended one.
    std::atomic<int> applied_kbps {0};
    /// Set by the sync encoding path, which cannot change the bitrate
    /// mid-session. Unset while the encoding loop is still starting, so an
    /// early recommendation waits for it instead of being dropped.
    std::atomic<bool> fixed_rate {false};
    /// When the encoding loop stopped an encoder to change its rate, until
    /// the first picture at the new one (encoding thread only).
    std::optional<std::chrono::steady_clock::time_point> restart_began;

    /**
     * @brief Ask the encoding loop for an encoder bitrate (control thread).
     *
     * The request always replaces the pending one, even when it is for the
     * rate in effect: the encoder may be reopening at another rate right now,
     * and only the encoding loop knows which one it ends up with (take).
     * @return Whether this is news, for logging: false when the same rate is
     *         already pending or in effect.
     */
    bool request(int kbps) {
      const int pending = requested_kbps.exchange(kbps, std::memory_order_acq_rel);
      return pending != kbps && kbps != applied_kbps.load(std::memory_order_acquire);
    }

    /**
     * @brief Take the pending request for an encoder (encoding thread).
     * @param current_kbps The rate the running encoder opened at.
     * @param ran_for How long ago the running encoder opened.
     * @return The rate to restart at, or 0 to keep encoding. A request stays
     *         pending while the encoder is younger than RESTART_INTERVAL; one
     *         for the current rate is dropped.
     */
    int take(int current_kbps, std::chrono::steady_clock::duration ran_for) {
      if (ran_for < RESTART_INTERVAL) {
        return 0;
      }
      const int requested = requested_kbps.exchange(0, std::memory_order_acq_rel);
      return requested == current_kbps ? 0 : requested;
    }
  };
}  // namespace video
