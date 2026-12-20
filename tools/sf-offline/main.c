/* SPDX-License-Identifier: MIT */
/*
 * sf-offline - Run a WAV file through the SonicFlow DSP chain, without PipeWire.
 *
 * Used for listening tests, regression checks and debugging DSP away from the RT path.
 * Processing goes through the same sf_chain_process() the RT thread will call, in blocks of
 * --block frames, so block-size bugs show up here too.
 *
 *   sf-offline [options] in.wav out.wav
 *     --trim DB              input trim           (-24 .. 12)
 *     --out DB               output gain          (-24 .. 12)
 *     --geq g1,...,g10       graphic EQ gains, dB (-12 .. 12), 31 Hz .. 16 kHz
 *     --peq TYPE:FREQ:Q:DB   parametric band, up to 8. TYPE = peak|lowshelf|highshelf|lowpass|highpass
 *     --block N              frames per call (default 1024)
 *
 * Output is 32-bit float WAV, so nothing is clipped on disk. The tool reports the output
 * peak and warns above 0 dBFS (there is no limiter until Milestone 4).
 */
#define _POSIX_C_SOURCE 200809L /* strtok_r */
#include <errno.h>
#include <math.h>
#include <sndfile.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core/sf_fpu.h"
#include "dsp/sf_chain.h"

static void usage(void)
{
    fprintf(stderr,
            "usage: sf-offline [--trim DB] [--out DB] [--geq g1,..,g10] "
            "[--peq TYPE:FREQ:Q:DB]... [--block N] in.wav out.wav\n");
}

static int parse_double(const char *s, double *out)
{
    char *end;
    errno = 0;
    *out = strtod(s, &end);
    return (errno == 0 && end != s && *end == '\0' && isfinite(*out)) ? 0 : -1;
}

static int parse_geq(const char *s, sf_chain_config *cfg)
{
    char buf[256];
    char *field = buf;
    unsigned b = 0;

    if (strlen(s) >= sizeof buf)
        return -1;
    strcpy(buf, s);
    /* Split by hand: strtok would silently skip empty fields like "1,,2". */
    for (;;) {
        char *comma = strchr(field, ',');
        double g;
        if (comma)
            *comma = '\0';
        if (b >= SF_EQ_GRAPHIC_BANDS || parse_double(field, &g) != 0)
            return -1;
        cfg->graphic_gain_db[b++] = (float)g;
        if (!comma)
            break;
        field = comma + 1;
    }
    return b == SF_EQ_GRAPHIC_BANDS ? 0 : -1;
}

static int parse_peq(const char *s, sf_eq_band_cfg *band)
{
    static const struct {
        const char *name;
        sf_biquad_type type;
    } types[] = {{"peak", SF_BQ_PEAKING},       {"lowshelf", SF_BQ_LOWSHELF},
                 {"highshelf", SF_BQ_HIGHSHELF}, {"lowpass", SF_BQ_LOWPASS},
                 {"highpass", SF_BQ_HIGHPASS}};
    char buf[128];
    char *save = NULL;
    char *f[4];
    int n = 0;

    if (strlen(s) >= sizeof buf)
        return -1;
    strcpy(buf, s);
    for (char *tok = strtok_r(buf, ":", &save); tok && n < 4; tok = strtok_r(NULL, ":", &save))
        f[n++] = tok;
    if (n != 4 || strtok_r(NULL, ":", &save) != NULL)
        return -1;

    band->enabled = false;
    for (size_t i = 0; i < sizeof types / sizeof types[0]; ++i)
        if (strcmp(f[0], types[i].name) == 0) {
            band->spec.type = types[i].type;
            band->enabled = true;
        }
    if (!band->enabled)
        return -1;
    if (parse_double(f[1], &band->spec.freq_hz) || parse_double(f[2], &band->spec.q) ||
        parse_double(f[3], &band->spec.gain_db))
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    sf_chain_config cfg;
    unsigned n_peq = 0;
    long block = 1024;
    const char *in_path = NULL, *out_path = NULL;
    int rc = 1;

    sf_chain_config_default(&cfg);
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        double d;

        if (strcmp(a, "--trim") == 0 && v && parse_double(v, &d) == 0) {
            cfg.input_trim_db = (float)d;
            ++i;
        } else if (strcmp(a, "--out") == 0 && v && parse_double(v, &d) == 0) {
            cfg.output_gain_db = (float)d;
            ++i;
        } else if (strcmp(a, "--geq") == 0 && v && parse_geq(v, &cfg) == 0) {
            ++i;
        } else if (strcmp(a, "--peq") == 0 && v && n_peq < SF_EQ_PARAM_BANDS &&
                   parse_peq(v, &cfg.param[n_peq]) == 0) {
            ++n_peq;
            ++i;
        } else if (strcmp(a, "--block") == 0 && v && parse_double(v, &d) == 0 && d >= 1 &&
                   d <= 65536 && d == floor(d)) {
            block = (long)d;
            ++i;
        } else if (a[0] != '-' && !in_path) {
            in_path = a;
        } else if (a[0] != '-' && !out_path) {
            out_path = a;
        } else {
            fprintf(stderr, "sf-offline: bad argument: %s\n", a);
            usage();
            return 2;
        }
    }
    if (!in_path || !out_path) {
        usage();
        return 2;
    }
    struct stat st_in, st_out;
    if (stat(in_path, &st_in) == 0 && stat(out_path, &st_out) == 0 &&
        st_in.st_dev == st_out.st_dev && st_in.st_ino == st_out.st_ino) {
        fprintf(stderr, "sf-offline: input and output are the same file\n");
        return 2;
    }

    SF_INFO info;
    memset(&info, 0, sizeof info);
    SNDFILE *in = sf_open(in_path, SFM_READ, &info);
    if (!in) {
        fprintf(stderr, "sf-offline: %s: %s\n", in_path, sf_strerror(NULL));
        return 1;
    }
    if (info.channels < 1 || info.channels > SF_MAX_CHANNELS) {
        fprintf(stderr, "sf-offline: %d channels not supported (1 or 2)\n", info.channels);
        sf_close(in);
        return 1;
    }
    const uint32_t ch = (uint32_t)info.channels;

    if (info.samplerate < (int)SF_MIN_SAMPLE_RATE || info.samplerate > (int)SF_MAX_SAMPLE_RATE) {
        fprintf(stderr, "sf-offline: sample rate %d Hz not supported (%d .. %d)\n",
                info.samplerate, (int)SF_MIN_SAMPLE_RATE, (int)SF_MAX_SAMPLE_RATE);
        sf_close(in);
        return 1;
    }

    sf_chain_params params;
    sf_status st = sf_chain_params_build(&cfg, (double)info.samplerate, &params);
    if (st != SF_OK) {
        fprintf(stderr, "sf-offline: invalid settings for %d Hz: %s\n", info.samplerate,
                sf_status_str(st));
        sf_close(in);
        return 1;
    }

    sf_chain *chain = malloc(sizeof *chain);
    float *inter = malloc((size_t)block * ch * sizeof *inter);
    float *planar[SF_MAX_CHANNELS] = {NULL, NULL};
    for (uint32_t c = 0; c < ch; ++c)
        planar[c] = malloc((size_t)block * sizeof(float));
    if (!chain || !inter || !planar[0] || (ch == 2 && !planar[1])) {
        fprintf(stderr, "sf-offline: out of memory\n");
        goto out_free;
    }
    st = sf_chain_init(chain, ch, &params);
    if (st != SF_OK) {
        fprintf(stderr, "sf-offline: chain init: %s\n", sf_status_str(st));
        goto out_free;
    }

    SF_INFO oinfo = {.samplerate = info.samplerate,
                     .channels = info.channels,
                     .format = SF_FORMAT_WAV | SF_FORMAT_FLOAT};
    SNDFILE *out = sf_open(out_path, SFM_WRITE, &oinfo);
    if (!out) {
        fprintf(stderr, "sf-offline: %s: %s\n", out_path, sf_strerror(NULL));
        goto out_free;
    }

    double peak = 0.0;
    bool failed = false;
    sf_count_t got, total = 0;
    sf_fpu_guard fpu; /* same FPU mode as the RT thread */
    sf_fpu_enter(&fpu);
    while ((got = sf_readf_float(in, inter, block)) > 0) {
        const uint32_t n = (uint32_t)got;
        for (uint32_t i = 0; i < n; ++i)
            for (uint32_t c = 0; c < ch; ++c)
                planar[c][i] = inter[i * ch + c];
        sf_chain_process(chain, &params, planar, n);
        for (uint32_t i = 0; i < n; ++i)
            for (uint32_t c = 0; c < ch; ++c) {
                const float y = planar[c][i];
                inter[i * ch + c] = y;
                if (fabs((double)y) > peak)
                    peak = fabs((double)y);
            }
        if (sf_writef_float(out, inter, got) != got) {
            fprintf(stderr, "sf-offline: write failed: %s\n", sf_strerror(out));
            failed = true;
            break;
        }
        total += got;
    }
    sf_fpu_leave(&fpu);
    if (!failed && (got < 0 || sf_error(in) != SF_ERR_NO_ERROR)) {
        fprintf(stderr, "sf-offline: read failed: %s\n", sf_strerror(in));
        failed = true;
    }
    if (!failed && info.frames > 0 && total != info.frames) {
        fprintf(stderr, "sf-offline: read %lld of %lld frames (truncated input?)\n",
                (long long)total, (long long)info.frames);
        failed = true;
    }
    if (sf_close(out) != 0 && !failed) {
        fprintf(stderr, "sf-offline: closing %s failed\n", out_path);
        failed = true;
    }
    if (failed) {
        unlink(out_path); /* don't leave a partial file that looks valid */
        goto out_free;
    }

    const double peak_db = peak > 0.0 ? 20.0 * log10(peak) : -INFINITY;
    printf("sf-offline: %lld frames, %d Hz, %u ch, output peak %.2f dBFS\n", (long long)total,
           info.samplerate, ch, peak_db);
    if (peak > 1.0)
        fprintf(stderr, "sf-offline: warning: output exceeds 0 dBFS (no limiter yet)\n");
    rc = 0;

out_free:
    for (uint32_t c = 0; c < SF_MAX_CHANNELS; ++c)
        free(planar[c]);
    free(inter);
    free(chain);
    sf_close(in);
    return rc;
}
