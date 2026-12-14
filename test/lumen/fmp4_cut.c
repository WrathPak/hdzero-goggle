/* Power-cut test for fragmented MP4: remuxes an input clip with the recorder's
 * MP4 options, then either finishes normally or dies mid-clip with _exit (no
 * trailer, no close), as a battery pull would.
 *   fmp4_cut <in> <out.mp4> <seconds before the cut | 0 = finish normally> */
#include <libavformat/avformat.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "record/mp4_frag.h"

int main(int argc, char **argv) {
    if (argc != 4)
        return 2;
    double const cut = atof(argv[3]);
    AVFormatContext *in = NULL, *out = NULL;
    if (avformat_open_input(&in, argv[1], NULL, NULL) < 0 || avformat_find_stream_info(in, NULL) < 0)
        return 3;
    if (avformat_alloc_output_context2(&out, NULL, NULL, argv[2]) < 0)
        return 4;
    out->flags |= AVFMT_FLAG_FLUSH_PACKETS; // as ffpack_open does
    for (unsigned i = 0; i < in->nb_streams; i++) {
        AVStream *st = avformat_new_stream(out, NULL);
        avcodec_parameters_copy(st->codecpar, in->streams[i]->codecpar);
        st->codecpar->codec_tag = 0;
        if (st->codecpar->codec_id == AV_CODEC_ID_HEVC)
            st->codecpar->codec_tag = MKTAG('h', 'v', 'c', '1');
        st->time_base = in->streams[i]->time_base;
    }
    if (avio_open(&out->pb, argv[2], AVIO_FLAG_WRITE) < 0)
        return 5;
    AVDictionary *opts = NULL;
    if (mp4_frag_applies(out->oformat->name)) {
        av_dict_set(&opts, "movflags", MP4_FRAG_MOVFLAGS, 0);
        av_dict_set(&opts, "frag_duration", MP4_FRAG_DURATION, 0);
    }
    if (avformat_write_header(out, &opts) < 0)
        return 6;
    av_dict_free(&opts);

    AVPacket *pkt = av_packet_alloc();
    while (av_read_frame(in, pkt) >= 0) {
        AVStream *ist = in->streams[pkt->stream_index];
        double const t = pkt->pts * av_q2d(ist->time_base);
        if (cut > 0 && t >= cut) {
            fprintf(stderr, "cut at %.2f s\n", t);
            _exit(0); // no trailer, no flush, no close
        }
        av_packet_rescale_ts(pkt, ist->time_base, out->streams[pkt->stream_index]->time_base);
        av_interleaved_write_frame(out, pkt);
    }
    av_write_frame(out, NULL);
    av_write_trailer(out);
    avio_closep(&out->pb);
    return 0;
}
