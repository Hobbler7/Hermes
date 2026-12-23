/**
 * @file tests/unit/test_video_session_links.cpp
 * @brief Adaptive bitrate requests.
 */
#include "src/video_session_links.h"

#include <gtest/gtest.h>

using namespace std::chrono_literals;

namespace {
  constexpr auto settled = video::bitrate_link_t::RESTART_INTERVAL;
}  // namespace

TEST(VideoBitrateLink, RestartsOnceTheEncoderHasSettled) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  EXPECT_TRUE(link.request(12'000));
  EXPECT_EQ(link.take(20'000, settled), 12'000);
  EXPECT_EQ(link.take(20'000, settled), 0);
}

TEST(VideoBitrateLink, KeepsARequestPendingWhileTheEncoderIsFresh) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  ASSERT_TRUE(link.request(12'000));
  EXPECT_EQ(link.take(20'000, settled - 1ms), 0);
  EXPECT_EQ(link.take(20'000, settled), 12'000);
}

TEST(VideoBitrateLink, TheLatestRequestWins) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  ASSERT_TRUE(link.request(12'000));
  ASSERT_TRUE(link.request(8'000));
  EXPECT_EQ(link.take(20'000, settled), 8'000);
}

TEST(VideoBitrateLink, IgnoresDuplicates) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  EXPECT_FALSE(link.request(20'000));
  EXPECT_TRUE(link.request(12'000));
  EXPECT_FALSE(link.request(12'000));
  EXPECT_EQ(link.take(20'000, settled), 12'000);
}

TEST(VideoBitrateLink, KeepsARequestMadeWhileTheEncoderReopens) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  // The encoding loop took 12 Mbps and is opening the encoder; 20 Mbps is
  // still the published rate when the client asks to go back to it.
  ASSERT_TRUE(link.request(12'000));
  ASSERT_EQ(link.take(20'000, settled), 12'000);
  link.request(20'000);
  link.applied_kbps = 12'000;
  EXPECT_EQ(link.take(12'000, settled), 20'000);
}

TEST(VideoBitrateLink, AskingForTheRateInEffectCancelsAPendingRequest) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  ASSERT_TRUE(link.request(12'000));
  EXPECT_FALSE(link.request(20'000));
  EXPECT_EQ(link.take(20'000, settled), 0);
}

TEST(VideoBitrateLink, DropsARequestForTheRateTheEncoderAlreadyRuns) {
  video::bitrate_link_t link;
  link.applied_kbps = 20'000;

  // The encoder restarted at 12 Mbps but has not published it yet.
  ASSERT_TRUE(link.request(12'000));
  EXPECT_EQ(link.take(12'000, settled), 0);
}
