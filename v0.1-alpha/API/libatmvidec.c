#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <unistd.h>

#include "../include/HAL/io.h"

#define MINIMP4_IMPLEMENTATION
#include "../include/minimp4.h"

extern int _mp4_RdCallback(int64_t offset, void *buffer, size_t size, void *token);

static struct {
    int fd;
    int mp4_open;
    int64_t file_size;
    MP4D_demux_t mp4;
    unsigned int track;
    unsigned int cur_frm;
    unsigned int tot_frm;
    unsigned int timescale;
    uint64_t total_duration;
    uint64_t elapsed_timestamp;
    int playing;
    int paused;
    int width;
    int height;
} vctx = {
    .fd = -1
};

static void vid_cleanup(void)
{
    if (vctx.mp4_open) {
        MP4D_close(&vctx.mp4);
        vctx.mp4_open = 0;
    }

    if (vctx.fd >= 0) {
        _AutumnSys_ioClose(vctx.fd);
    }

    memset(&vctx, 0, sizeof(vctx));
    vctx.fd = -1;
}

static int vid_read_all(int fd, void *buffer, size_t size)
{
    size_t done = 0;

    while (done < size) {
        ssize_t r = _AutumnSys_ioRead(
            fd,
            (char *)buffer + done,
            size - done
        );

        if (r <= 0)
            return -1;

        done += (size_t)r;
    }

    return 0;
}

int AutumnAPI_LoadVid(const char *path)
{
    if (!path || !*path)
        return -1;

    vid_cleanup();

    vctx.fd = _AutumnSys_ioOpen(path, 0, 0);
    if (vctx.fd < 0)
        return -2;

    off_t size = _AutumnSys_ioLseek(vctx.fd, 0, SEEK_END);
    if (size <= 0) {
        vid_cleanup();
        return -3;
    }

    vctx.file_size = (int64_t)size;

    if (_AutumnSys_ioLseek(vctx.fd, 0, SEEK_SET) < 0) {
        vid_cleanup();
        return -3;
    }

    if (!MP4D_open(
            &vctx.mp4,
            _mp4_RdCallback,
            &vctx.fd,
            vctx.file_size)) {
        vid_cleanup();
        return -4;
    }

    vctx.mp4_open = 1;

    int video_found = 0;

    for (unsigned int i = 0; i < vctx.mp4.track_count; i++) {
        MP4D_track_t *track = &vctx.mp4.track[i];

        if (track->handler_type == MP4D_HANDLER_TYPE_VIDE) {
            vctx.track = i;
            vctx.tot_frm = track->sample_count;
            vctx.width = (int)track->SampleDescription.video.width;
            vctx.height = (int)track->SampleDescription.video.height;
            vctx.timescale = track->timescale;

            vctx.total_duration =
                ((uint64_t)track->duration_hi << 32) |
                track->duration_lo;

            video_found = 1;
            break;
        }
    }

    if (!video_found || !vctx.tot_frm) {
        vid_cleanup();
        return -5;
    }

    vctx.cur_frm = 0;
    vctx.elapsed_timestamp = 0;
    vctx.playing = 1;
    vctx.paused = 0;

    printf("Video Resolution: %dx%d\n", vctx.width, vctx.height);
    printf("Total Frames: %u\n", vctx.tot_frm);

    return 0;
}

void AutumnAPI_GetVidPlayTime(int *elapsed, int *total)
{
    if (!elapsed || !total)
        return;

    *elapsed = 0;
    *total = 0;

    if (!vctx.mp4_open || !vctx.timescale)
        return;

    uint64_t elapsed_seconds =
        vctx.elapsed_timestamp / vctx.timescale;

    uint64_t total_seconds =
        vctx.total_duration / vctx.timescale;

    *elapsed = elapsed_seconds > INT_MAX
        ? INT_MAX : (int)elapsed_seconds;

    *total = total_seconds > INT_MAX
        ? INT_MAX : (int)total_seconds;
}

int AutumnAPI_GetNextVidFrm(void *buf, size_t frm_siz, size_t *out_size)
{
    if (out_size)
        *out_size = 0;

    if (!vctx.mp4_open || !vctx.playing || vctx.paused)
        return 0;

    if (!buf || !out_size)
        return -1;

    if (vctx.cur_frm >= vctx.tot_frm) {
        vctx.playing = 0;
        vctx.elapsed_timestamp = vctx.total_duration;
        printf("\nVideo playback completed!\n");
        return 0;
    }

    unsigned int frame_bytes = 0;
    unsigned int timestamp = 0;
    unsigned int duration = 0;

    MP4D_file_offset_t offset = MP4D_frame_offset(
        &vctx.mp4,
        vctx.track,
        vctx.cur_frm,
        &frame_bytes,
        &timestamp,
        &duration
    );

    if (!frame_bytes)
        return -1;

    if ((uint64_t)offset > (uint64_t)vctx.file_size ||
        (uint64_t)frame_bytes > (uint64_t)vctx.file_size - (uint64_t)offset)
        return -1;

    if ((size_t)frame_bytes > frm_siz)
        return -1;

    if (_AutumnSys_ioLseek(vctx.fd, (off_t)offset, SEEK_SET) < 0)
        return -1;

    if (vid_read_all(vctx.fd, buf, frame_bytes) < 0)
        return -1;

    *out_size = frame_bytes;
    vctx.elapsed_timestamp = timestamp;
    vctx.cur_frm++;

    return 1;
}

int AutumnAPI_StopVid(void)
{
    vid_cleanup();
    printf("Video stopped!\n");
    return 0;
}

int AutumnAPI_PauseVid(void)
{
    if (vctx.playing)
        vctx.paused = 1;

    return 0;
}

int AutumnAPI_ResumeVid(void)
{
    if (vctx.playing)
        vctx.paused = 0;

    return 0;
}

int AutumnAPI_ReplayVid(void)
{
    if (!vctx.mp4_open)
        return -1;

    vctx.cur_frm = 0;
    vctx.elapsed_timestamp = 0;
    vctx.paused = 0;
    vctx.playing = 1;

    return 0;
}

int AutumnAPI_GetVidStat(void)
{
    return vctx.playing && !vctx.paused;
}
