#ifndef __VIDEO_CAPTURE_H__
#define __VIDEO_CAPTURE_H__

#include <cstdint>
#include <string>

// Only the names, so that nobody else needs the headers of FFmpeg.
struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct AVStream;
struct SwsContext;

/** \brief Writes pictures as a video (H.264) straight into its file.
 *
 * An error does not end the simulation. The functions print the reason and
 * return false, and the recording has to be closed.
 */
class VideoCapture {
  public:
    VideoCapture() = default;
    ~VideoCapture();

    VideoCapture(const VideoCapture &) = delete;
    VideoCapture &operator=(const VideoCapture &) = delete;

    /** \brief The ending of the file name decides about the container, e.g. mp4 or mkv. */
    bool init(int width, int height, int framesPerSecond, const std::string &filename);

    /** \brief Adds the next picture. It is scaled if it does not have the size of the video.
     *
     * \param[in] data four bytes per pixel in the order alpha, blue, green, red
     */
    bool addFrame(const uint8_t *data, int width, int height);

    /** \brief Writes what is still waiting in the encoder. Without it, the file cannot be played. */
    bool finish();

  private:
    bool __encode(AVFrame *frame);
    bool __failed(const std::string &what, int error = 0);
    void __free();

    AVFormatContext *_format     = nullptr;
    AVCodecContext  *_encoder    = nullptr;
    AVStream        *_stream     = nullptr; // belongs to _format
    AVFrame         *_frame      = nullptr;
    SwsContext      *_scaler     = nullptr;
    int64_t          _frameIndex = 0;
    bool             _started    = false;   // the beginning of the file is written
    std::string      _filename;
};

#endif // __VIDEO_CAPTURE_H__
