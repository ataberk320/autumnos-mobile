#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <tinyalsa/pcm.h>
#include <tinyalsa/mixer.h>

#include "../../include/HAL/sound.h"
#include "../../include/HAL/HAL_Symb.h"

#define ALSA_CARD 0
#define ALSA_DEVICE 0

static struct pcm_config make_pcm_config(int channels, int rate)
{
    struct pcm_config config = {
        .channels = channels,
        .rate = rate,
        .period_size = 1024,
        .period_count = 4,
        .format = PCM_FORMAT_S16_LE,
        .start_threshold = 0,
        .stop_threshold = 0,
        .silence_threshold = 0,
        .silence_size = 0,
        .avail_min = 0
    };

    return config;
}

/* OSS */
int hal_sndinit(shw* hw, int channels, int samp_r)
{
    hw->fd = open("/dev/dsp", O_WRONLY);

    if (hw->fd < 0)
        return -1;

    int frag = 0x00060008;
    int fmt = AFMT_S16_LE;
    int st = (channels == 2);

    if (ioctl(hw->fd, SNDCTL_DSP_SETFRAGMENT, &frag) < 0 ||
        ioctl(hw->fd, SNDCTL_DSP_SETFMT, &fmt) < 0 ||
        ioctl(hw->fd, SNDCTL_DSP_STEREO, &st) < 0 ||
        ioctl(hw->fd, SNDCTL_DSP_SPEED, &samp_r) < 0) {
        close(hw->fd);
        hw->fd = -1;
        return -1;
    }

    hw->channels = channels;
    hw->sample_rate = samp_r;

    return 0;
}

int hal_sndwrite(shw* hw, const short* buffer, int samples)
{
    if (!hw || hw->fd < 0 || !buffer || samples <= 0)
        return 0;

    audio_buf_info info;

    if (ioctl(hw->fd, SNDCTL_DSP_GETOSPACE, &info) < 0)
        return 0;

    int to_write = samples * sizeof(short);

    if (to_write > info.bytes)
        to_write = info.bytes;

    to_write -= to_write % (hw->channels * sizeof(short));

    if (to_write <= 0)
        return 0;

    int bytes_written = write(hw->fd, buffer, to_write);

    if (bytes_written < 0)
        return (errno == EAGAIN || errno == EWOULDBLOCK) ? 0 : -1;

    return bytes_written / sizeof(short);
}

void hal_setvol(shw* hw, int volume)
{
    if (!hw)
        return;

    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;

    int mixer_fd = open("/dev/mixer", O_RDWR);

    if (mixer_fd < 0)
        return;

    int vol = (volume << 8) | volume;
    ioctl(mixer_fd, MIXER_WRITE(SOUND_MIXER_VOLUME), &vol);

    close(mixer_fd);
}

void hal_sndcls(shw* hw)
{
    if (hw && hw->fd >= 0) {
        close(hw->fd);
        hw->fd = -1;
    }
}

/* Modern ALSA / TinyALSA */
int hal_compsndinit(shw* hw, int channels, int samp_r)
{
    if (!hw || channels < 1 || channels > 2 || samp_r <= 0)
        return -1;

    hw->pcm = NULL;
    hw->mixer = NULL;
    hw->volume_ctl = NULL;
    hw->fd = -1;

    struct pcm_config config = make_pcm_config(channels, samp_r);

    struct pcm *pcm = pcm_open(
        ALSA_CARD,
        ALSA_DEVICE,
        PCM_OUT,
        &config
    );

    if (!pcm)
        return -1;

    if (!pcm_is_ready(pcm)) {
        fprintf(stderr, "TinyALSA PCM error: %s\n", pcm_get_error(pcm));
        pcm_close(pcm);
        return -1;
    }

    hw->pcm = pcm;
    hw->channels = channels;
    hw->sample_rate = samp_r;

    struct mixer *mixer = mixer_open(ALSA_CARD);

    if (mixer) {
        hw->mixer = mixer;

        struct mixer_ctl *ctl =
            mixer_get_ctl_by_name(mixer, "Master Playback Volume");

        if (!ctl)
            ctl = mixer_get_ctl_by_name(mixer, "PCM Playback Volume");

        hw->volume_ctl = ctl;
    }

    return 0;
}

int hal_compsndwrite(shw* hw, const short* buf, int samples)
{
    if (!hw || !hw->pcm || !buf || samples <= 0)
        return 0;

    unsigned int channels = (unsigned int)hw->channels;

    if (channels == 0)
        return -1;

    unsigned int frames = (unsigned int)samples / channels;

    if (frames == 0)
        return 0;

    struct pcm *pcm = (struct pcm *)hw->pcm;

    int result = pcm_writei(pcm, buf, frames);

    if (result < 0) {
        fprintf(stderr, "TinyALSA write error: %s\n", pcm_get_error(pcm));
        return 0;
    }

    return result * (int)channels;
}

void hal_compsndcls(shw* hw)
{
    if (!hw)
        return;

    if (hw->pcm) {
        pcm_close((struct pcm *)hw->pcm);
        hw->pcm = NULL;
    }

    if (hw->mixer) {
        mixer_close((struct mixer *)hw->mixer);
        hw->mixer = NULL;
        hw->volume_ctl = NULL;
    }
}

static int hal_comp_setvol(shw* hw, int volume)
{
    if (!hw || !hw->volume_ctl)
        return -1;

    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;

    return mixer_ctl_set_percent(
        (struct mixer_ctl *)hw->volume_ctl,
        0,
        volume
    );
}

typedef struct {
    hal_dev_t base;
    int (*Init)(shw*, int, int);
    int (*Write)(shw*, const short*, int);
    void (*SetVol)(shw*, int);
    void (*Close)(shw*);
    int (*CompInit)(shw*, int, int);
    int (*CompWrite)(shw*, const short*, int);
    void (*CompClose)(shw*);
} snd_dev_t;

static int snd_bind_dev(
    const struct hal_mod_t* module,
    const char* name,
    struct hal_dev_t** device)
{
    snd_dev_t* dev = calloc(1, sizeof(snd_dev_t));

    if (!dev)
        return -1;

    dev->base.common = (hal_mod_t*)module;
    dev->Init = hal_sndinit;
    dev->Write = hal_sndwrite;
    dev->SetVol = hal_setvol;
    dev->Close = hal_sndcls;
    dev->CompInit = hal_compsndinit;
    dev->CompWrite = hal_compsndwrite;
    dev->CompClose = hal_compsndcls;

    *device = (hal_dev_t*)dev;

    return 0;
}

hal_mod_t HAL_MODULE_INFO_SYM = {
    .id = "sound",
    .version = 1,
    .open = snd_bind_dev
};
