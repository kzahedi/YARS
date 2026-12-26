#include "VideoCapture.h"

// Must compile with FFmpeg 4.4 (Ubuntu 22.04) and with the current one.
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

#include <iostream>

using namespace std;

VideoCapture::~VideoCapture()
{
  __free();
}

bool VideoCapture::init(int width, int height, int framesPerSecond, const string &filename)
{
  int err;
  _filename = filename;

  // H.264 with 4:2:0 only knows even sizes.
  width  -= width % 2;
  height -= height % 2;
  if (width <= 0 || height <= 0 || framesPerSecond <= 0)
    return __failed("size or frame rate is not possible");

  if ((err = avformat_alloc_output_context2(&_format, NULL, NULL, filename.c_str())) < 0)
    return __failed("unknown container", err);

  const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_H264);
  if (!codec)
    return __failed("FFmpeg has no encoder for H.264");

  _stream  = avformat_new_stream(_format, NULL);
  _encoder = avcodec_alloc_context3(codec);
  _frame   = av_frame_alloc();
  if (!_stream || !_encoder || !_frame)
    return __failed("not enough memory");

  _encoder->width        = width;
  _encoder->height       = height;
  _encoder->pix_fmt      = AV_PIX_FMT_YUV420P;
  _encoder->time_base    = AVRational{1, framesPerSecond};
  _encoder->framerate    = AVRational{framesPerSecond, 1};
  _encoder->gop_size     = 12;
  // The pictures are stored in the order in which they are shown, which every
  // player and every cutting program understands.
  _encoder->max_b_frames = 0;
  // Only for encoders that do not know the constant quality (crf) below.
  _encoder->bit_rate     = (int64_t)width * height * framesPerSecond / 5;
  av_opt_set(_encoder->priv_data, "preset", "veryfast", 0);
  av_opt_set(_encoder->priv_data, "crf", "1", 0);
  if (_format->oformat->flags & AVFMT_GLOBALHEADER)
    _encoder->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

  if ((err = avcodec_open2(_encoder, codec, NULL)) < 0)
    return __failed("the encoder does not start", err);

  // After opening, because only then the encoder has written its header.
  if ((err = avcodec_parameters_from_context(_stream->codecpar, _encoder)) < 0)
    return __failed("the encoder does not fit to the container", err);
  _stream->time_base      = _encoder->time_base;
  _stream->avg_frame_rate = _encoder->framerate;

  _frame->format = _encoder->pix_fmt;
  _frame->width  = width;
  _frame->height = height;
  if ((err = av_frame_get_buffer(_frame, 0)) < 0)
    return __failed("not enough memory", err);

  if (!(_format->oformat->flags & AVFMT_NOFILE) &&
      (err = avio_open(&_format->pb, filename.c_str(), AVIO_FLAG_WRITE)) < 0)
    return __failed("the file cannot be written", err);

  if ((err = avformat_write_header(_format, NULL)) < 0)
    return __failed("the file cannot be started", err);

  _started = true;
  return true;
}

bool VideoCapture::addFrame(const uint8_t *data, int width, int height)
{
  int err;
  if (!_started)
    return false;

  // Ogre's PF_R8G8B8A8 is the number 0xRRGGBBAA. On a little-endian computer
  // its bytes are A, B, G, R.
  _scaler = sws_getCachedContext(_scaler, width, height, AV_PIX_FMT_ABGR,
                                 _frame->width, _frame->height, AV_PIX_FMT_YUV420P,
                                 SWS_BICUBIC, NULL, NULL, NULL);
  if (!_scaler)
    return __failed("the picture cannot be converted");

  // The encoder may still hold the picture before.
  if ((err = av_frame_make_writable(_frame)) < 0)
    return __failed("not enough memory", err);

  const uint8_t *const source[1] = {data};
  const int lineSize[1]          = {4 * width};
  sws_scale(_scaler, source, lineSize, 0, height, _frame->data, _frame->linesize);

  _frame->pts = _frameIndex++;
  return __encode(_frame);
}

bool VideoCapture::finish()
{
  bool good = _started;
  if (_started)
  {
    int err;
    good = __encode(NULL);
    if ((err = av_write_trailer(_format)) < 0)
      good = __failed("the end of the file cannot be written", err);
    if (!(_format->oformat->flags & AVFMT_NOFILE) && (err = avio_closep(&_format->pb)) < 0)
      good = __failed("the file cannot be closed", err);
  }
  __free();
  return good;
}

/** Without a frame: gets everything that is left. */
bool VideoCapture::__encode(AVFrame *frame)
{
  int err;
  if ((err = avcodec_send_frame(_encoder, frame)) < 0)
    return __failed("the picture cannot be encoded", err);

  AVPacket *packet = av_packet_alloc();
  if (!packet)
    return __failed("not enough memory");

  while ((err = avcodec_receive_packet(_encoder, packet)) >= 0)
  {
    if (packet->duration == 0) // not set by older versions of FFmpeg
      packet->duration = 1;
    av_packet_rescale_ts(packet, _encoder->time_base, _stream->time_base);
    packet->stream_index = _stream->index;
    if ((err = av_interleaved_write_frame(_format, packet)) < 0)
      break;
  }
  av_packet_free(&packet);

  if (err != AVERROR(EAGAIN) && err != AVERROR_EOF)
    return __failed("the picture cannot be written", err);
  return true;
}

bool VideoCapture::__failed(const string &what, int error)
{
  cout << "Video " << _filename << ": " << what;
  if (error < 0)
  {
    char text[AV_ERROR_MAX_STRING_SIZE] = "";
    av_strerror(error, text, sizeof(text));
    cout << " (" << text << ")";
  }
  cout << endl;
  return false;
}

void VideoCapture::__free()
{
  if (_format && _format->pb && !(_format->oformat->flags & AVFMT_NOFILE))
    avio_closep(&_format->pb);
  avformat_free_context(_format);
  avcodec_free_context(&_encoder);
  av_frame_free(&_frame);
  sws_freeContext(_scaler);
  _format  = nullptr;
  _stream  = nullptr;
  _scaler  = nullptr;
  _started = false;
}
