#include <yars/view/gui/VideoCapture.h>

#include <gtest/gtest.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

#include <filesystem>
#include <string>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {

/** One colour everywhere, in the order in which Ogre gives the bytes. */
std::vector<uint8_t> picture(int width, int height, uint8_t red, uint8_t green, uint8_t blue)
{
  std::vector<uint8_t> data(width * height * 4);
  for (size_t i = 0; i < data.size(); i += 4)
  {
    data[i]     = 255;
    data[i + 1] = blue;
    data[i + 2] = green;
    data[i + 3] = red;
  }
  return data;
}

struct Shown
{
  double time; // in seconds
  int width, height;
  int y, u, v; // in the middle
};

/** What a player shows, in its order. */
std::vector<Shown> play(const std::string &file)
{
  std::vector<Shown> shown;
  AVFormatContext *format = NULL;
  if (avformat_open_input(&format, file.c_str(), NULL, NULL) < 0)
    return shown;
  avformat_find_stream_info(format, NULL);
  AVStream *stream        = format->streams[0];
  const AVCodec *codec    = avcodec_find_decoder(stream->codecpar->codec_id);
  AVCodecContext *decoder = avcodec_alloc_context3(codec);
  avcodec_parameters_to_context(decoder, stream->codecpar);
  avcodec_open2(decoder, codec, NULL);
  AVPacket *packet = av_packet_alloc();
  AVFrame *frame   = av_frame_alloc();
  bool more        = true;
  while (more)
  {
    more = av_read_frame(format, packet) >= 0;
    avcodec_send_packet(decoder, more ? packet : NULL);
    av_packet_unref(packet);
    while (avcodec_receive_frame(decoder, frame) >= 0)
    {
      const int x = frame->width / 2, y = frame->height / 2;
      shown.push_back({frame->best_effort_timestamp * av_q2d(stream->time_base), frame->width, frame->height,
                       frame->data[0][y * frame->linesize[0] + x],
                       frame->data[1][y / 2 * frame->linesize[1] + x / 2],
                       frame->data[2][y / 2 * frame->linesize[2] + x / 2]});
    }
  }
  av_frame_free(&frame);
  av_packet_free(&packet);
  avcodec_free_context(&decoder);
  avformat_close_input(&format);
  return shown;
}

class VideoCaptureTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
      _directory = fs::temp_directory_path() / ("yars-video-test-" + std::to_string(getpid()));
      fs::create_directories(_directory);
    }
    void TearDown() override { fs::remove_all(_directory); }
    std::string file(const std::string &name) { return (_directory / name).string(); }

    fs::path _directory;
};

} // namespace

TEST_F(VideoCaptureTest, AllPicturesInTheirOrderAndAtTheirTime)
{
  for (std::string name : {"a.mp4", "a.mkv"})
  {
    VideoCapture video;
    ASSERT_TRUE(video.init(64, 48, 30, file(name)));
    for (int i = 0; i < 50; i++)
      ASSERT_TRUE(video.addFrame(picture(64, 48, 5 * i, 5 * i, 5 * i).data(), 64, 48));
    ASSERT_TRUE(video.finish());

    std::vector<Shown> shown = play(file(name));
    ASSERT_EQ(shown.size(), 50u) << name;
    for (int i = 0; i < 50; i++)
    {
      EXPECT_NEAR(shown[i].time, i / 30.0, 0.001) << name;
      EXPECT_NEAR(shown[i].y, 16 + 5 * i * 219 / 255.0, 2) << name << ", picture " << i;
    }
  }
}

TEST_F(VideoCaptureTest, Colours)
{
  VideoCapture video;
  ASSERT_TRUE(video.init(64, 48, 30, file("colours.mp4")));
  ASSERT_TRUE(video.addFrame(picture(64, 48, 255, 0, 0).data(), 64, 48));
  ASSERT_TRUE(video.addFrame(picture(64, 48, 0, 0, 255).data(), 64, 48));
  ASSERT_TRUE(video.finish());

  std::vector<Shown> shown = play(file("colours.mp4"));
  ASSERT_EQ(shown.size(), 2u);
  EXPECT_GT(shown[0].v, 200); // red
  EXPECT_GT(shown[1].u, 200); // blue
}

TEST_F(VideoCaptureTest, OddSizeAndPicturesOfAnotherSize)
{
  VideoCapture video;
  ASSERT_TRUE(video.init(65, 49, 30, file("size.mp4")));
  ASSERT_TRUE(video.addFrame(picture(65, 49, 100, 100, 100).data(), 65, 49));
  ASSERT_TRUE(video.addFrame(picture(200, 31, 100, 100, 100).data(), 200, 31));
  ASSERT_TRUE(video.finish());

  std::vector<Shown> shown = play(file("size.mp4"));
  ASSERT_EQ(shown.size(), 2u);
  for (const Shown &s : shown)
  {
    EXPECT_EQ(s.width, 64);
    EXPECT_EQ(s.height, 48);
    EXPECT_NEAR(s.y, 16 + 100 * 219 / 255.0, 2);
  }
}

TEST_F(VideoCaptureTest, TwoAtTheSameTimeAndNoOtherFiles)
{
  VideoCapture one, two;
  ASSERT_TRUE(one.init(64, 48, 30, file("one.mp4")));
  ASSERT_TRUE(two.init(64, 48, 30, file("two.mp4")));
  for (int i = 0; i < 20; i++)
  {
    ASSERT_TRUE(one.addFrame(picture(64, 48, 0, 0, 0).data(), 64, 48));
    ASSERT_TRUE(two.addFrame(picture(64, 48, 255, 255, 255).data(), 64, 48));
  }
  EXPECT_EQ(std::distance(fs::directory_iterator(_directory), fs::directory_iterator()), 2);
  ASSERT_TRUE(one.finish());
  ASSERT_TRUE(two.finish());

  std::vector<Shown> black = play(file("one.mp4")), white = play(file("two.mp4"));
  ASSERT_EQ(black.size(), 20u);
  ASSERT_EQ(white.size(), 20u);
  for (int i = 0; i < 20; i++)
  {
    EXPECT_LT(black[i].y, 20);
    EXPECT_GT(white[i].y, 230);
  }
}

TEST_F(VideoCaptureTest, ErrorsAreToldAndNothingEnds)
{
  VideoCapture video;
  EXPECT_FALSE(video.init(64, 48, 30, file("no/such/folder/a.mp4")));
  EXPECT_FALSE(video.addFrame(picture(64, 48, 0, 0, 0).data(), 64, 48));
  EXPECT_FALSE(video.finish());

  EXPECT_FALSE(VideoCapture().init(64, 48, 30, file("a.nothing")));
  EXPECT_FALSE(VideoCapture().init(64, 48, 0, file("a.mp4")));
  EXPECT_FALSE(VideoCapture().init(1, 1, 30, file("a.mp4")));
}
