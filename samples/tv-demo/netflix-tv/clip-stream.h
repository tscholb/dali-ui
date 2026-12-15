// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <string>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

namespace NetflixTv
{
// Each worker reads only its own track. A slow audio device must not hold
// up frame delivery, and card previews never open an audio codec.
struct ClipStream
{
  ClipStream() = default;
  ClipStream(const ClipStream&) = delete;
  ClipStream& operator=(const ClipStream&) = delete;

  ~ClipStream()
  {
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&input);
  }

  bool Open(const std::string& file, AVMediaType type)
  {
    AVDictionary* opts = nullptr;
    av_dict_set(&opts, "protocol_whitelist", "file", 0);
    const int result = avformat_open_input(&input, file.c_str(), av_find_input_format("mov"), &opts);
    av_dict_free(&opts);
    if(result < 0 || !packet || !frame) return false;

    // The MP4 header has the track table. Avoid probing unrelated codecs.
    const AVCodec* decoder = nullptr;
    const int      index   = av_find_best_stream(input, type, -1, -1, &decoder, 0);
    if(index < 0 || !decoder) return false;
    stream = input->streams[index];
    for(unsigned i = 0; i < input->nb_streams; ++i)
    {
      auto* track = input->streams[i];
      if(track != stream) track->discard = AVDISCARD_ALL;
    }
    codec = avcodec_alloc_context3(decoder);
    if(!codec || avcodec_parameters_to_context(codec, stream->codecpar) < 0) return false;
    codec->pkt_timebase = stream->time_base;
    codec->thread_count = 1;
    codec->max_pixels   = 4096 * 2304;
    return avcodec_open2(codec, decoder, nullptr) >= 0;
  }

  bool Next()
  {
    for(;;)
    {
      const int received = avcodec_receive_frame(codec, frame);
      if(received != AVERROR(EAGAIN)) return received == 0;
      const bool end = av_read_frame(input, packet) < 0;
      if(!end && packet->stream_index != stream->index)
      {
        av_packet_unref(packet);
        continue;
      }
      const int sent = avcodec_send_packet(codec, end ? nullptr : packet);
      av_packet_unref(packet);
      if(sent < 0) return false;
    }
  }

  AVFormatContext* input{};
  AVStream*        stream{};
  AVCodecContext*  codec{};
  AVFrame*         frame{av_frame_alloc()};
  AVPacket*        packet{av_packet_alloc()};
};
} // namespace NetflixTv
