// SPDX-License-Identifier: Apache-2.0
// Host fallback when only the FFmpeg development libraries are installed.
// Remux a short video-only GOP sequence. No encoder or audio decoder required.
#include <libavformat/avformat.h>
#include <libavutil/mathematics.h>

int main(int argc, char** argv)
{
  AVFormatContext *input = NULL, *output = NULL;
  AVPacket* packet = av_packet_alloc();
  int result = 1;
  if(argc != 3 || !packet || avformat_open_input(&input, argv[1], NULL, NULL) < 0 ||
     avformat_find_stream_info(input, NULL) < 0 ||
     avformat_alloc_output_context2(&output, NULL, "mp4", argv[2]) < 0)
    goto done;
  int index = av_find_best_stream(input, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
  if(index < 0) goto done;
  AVStream* source = input->streams[index];
  AVStream* target = avformat_new_stream(output, NULL);
  if(!target || avcodec_parameters_copy(target->codecpar, source->codecpar) < 0) goto done;
  target->time_base = source->time_base;
  if(avio_open(&output->pb, argv[2], AVIO_FLAG_WRITE) < 0 ||
     avformat_write_header(output, NULL) < 0) goto done;
  if(av_seek_frame(input, index, av_rescale_q(10, (AVRational){1, 1}, source->time_base),
                   AVSEEK_FLAG_BACKWARD) < 0) goto done;

  int64_t start = AV_NOPTS_VALUE;
  while(av_read_frame(input, packet) >= 0)
  {
    if(packet->stream_index == index && packet->dts != AV_NOPTS_VALUE)
    {
      if(start == AV_NOPTS_VALUE) start = packet->dts;
      packet->dts -= start;
      packet->pts -= start;
      if(av_compare_ts(packet->dts, source->time_base, 7500, (AVRational){1, 1000}) >= 0)
      {
        result = av_write_trailer(output) < 0;
        break;
      }
      packet->stream_index = 0;
      packet->pos = -1;
      av_packet_rescale_ts(packet, source->time_base, target->time_base);
      if(av_interleaved_write_frame(output, packet) < 0) goto done;
    }
    av_packet_unref(packet);
  }
done:
  av_packet_free(&packet);
  if(output) avio_closep(&output->pb);
  avformat_free_context(output);
  avformat_close_input(&input);
  return result;
}
