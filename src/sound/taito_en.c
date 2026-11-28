// SPDX-License-Identifier: BSD-3-Clause
// Copyright Bryan McPhail, Aaron Giles, R. Belmont, Philip Bennett (MAME Taito EN).
// Copyright Christian Brunschen (MAME ESQ pump), hap and AJR (MAME MB8421).
// Copyright Mariusz Wojcieszek, R. Belmont, Joseph Zatarski (MAME MC68681).
// Copyright Fabio Priuli, Philip Bennett, hap (MAME MB87078).
#include <time.h>
#include "taito_en.h"
#include "es5505.h"
#include "es5510.h"
#include "m68k.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { AUDIO_CAPACITY = 65536, DUART_READY = 8, MAX_CPU_SLICE = 128 };

typedef struct {
    uint8_t mode[2], clock_select;
    bool second_mode, tx_enabled;
    double tx_deadline;
} en_duart_channel_t;

typedef struct {
    uint8_t acr, isr, imr, ivr, opr, opcr;
    uint16_t reload;
    bool half_period, running, vector_read;
    double deadline;
    en_duart_channel_t channel[2];
} en_duart_t;

struct taito_en {
    const uint8_t *program_rom;
    unsigned char *cpu_context, *caller_context;
    bool reset, reset_pending;
    uint8_t ram[65536], dpram[EN_DPRAM_SIZE];
    bool intl, intr;
    en_duart_t duart;
    es5505_t otis;
    es5510_t esp;
    uint8_t volume_select;
    uint16_t volume_latch[4];
    double gain[2];
    uint64_t time, cpu_time;
    /* Audio time uses EN_OUTPUT_HZ ticks per CPU cycle. */
    uint64_t last_native, next_native, next_output;
    double previous[2];
    int16_t audio[AUDIO_CAPACITY][2];
    unsigned audio_read, audio_count;
};

static taito_en_t *active_board;

taito_en_t *en_musashi_active(void)
{
    return active_board;
}

static int16_t pcm16(double sample)
{
    if (sample > 32767) return 32767;
    if (sample < -32768) return -32768;
    return (int16_t)sample;
}

int rg_prof_on = 0;
unsigned long long rg_prof_ns[8];
unsigned long long rg_prof_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}

static void mix_native(taito_en_t *en, double stereo[2])
{
    int32_t samples[8];
    double input[8];
    unsigned long long p0 = rg_prof_on ? rg_prof_now() : 0;
    es5505_sample(&en->otis, samples);
    unsigned long long p1 = rg_prof_on ? rg_prof_now() : 0;
    for (unsigned i = 0; i < 8; i++) {
        int32_t sample = samples[i];
        if (sample > 524287) sample = 524287;
        if (sample < -524288) sample = -524288;
        input[i] = sample * (0.18 / 16) * en->gain[i & 1];
        if (i >= 2)
            en->esp.serial[i - 2] = pcm16(input[i]);
    }
    es5510_run_frame(&en->esp);
    if (rg_prof_on) { rg_prof_ns[4] += p1 - p0; rg_prof_ns[5] += rg_prof_now() - p1; }
    for (unsigned i = 0; i < 2; i++)
        stereo[i] = (input[i] + en->esp.serial[6 + i]) * (0.5 * en->gain[i]);
}

static uint64_t native_period(const taito_en_t *en)
{
    unsigned rate = EN_CPU_HZ / (16 * (en->otis.active + 1));
    return (uint64_t)EN_CPU_HZ * EN_OUTPUT_HZ / rate;
}

static void sync_audio(taito_en_t *en, uint64_t cycles)
{
    uint64_t now = cycles * EN_OUTPUT_HZ;
    uint64_t period = native_period(en);
    while (en->next_native <= now) {
        double sample[2];
        mix_native(en, sample);
        uint64_t start = en->last_native;
        uint64_t end = en->next_native;
        while (en->next_output <= end) {
            double mix = (double)(en->next_output - start) / (double)(end - start);
            if (en->audio_count == AUDIO_CAPACITY) {
                en->audio_read = (en->audio_read + 1) % AUDIO_CAPACITY;
                en->audio_count--;
            }
            unsigned slot = (en->audio_read + en->audio_count++) % AUDIO_CAPACITY;
            for (unsigned i = 0; i < 2; i++)
                en->audio[slot][i] = pcm16(en->previous[i] + mix * (sample[i] - en->previous[i]));
            en->next_output += EN_CPU_HZ;
        }
        en->previous[0] = sample[0];
        en->previous[1] = sample[1];
        en->last_native = en->next_native;
        en->next_native += period;
    }
}

static uint64_t access_time(const taito_en_t *en)
{
    int elapsed = m68k_cycles_run();
    return en->cpu_time + (elapsed > 0 ? (unsigned)elapsed : 0);
}

static unsigned counter_rate(const en_duart_t *duart)
{
    unsigned mode = (duart->acr >> 4) & 7;
    /* MAME models the external IP2 clock modes with the DUART clock. */
    if (mode == 3 || mode == 7)
        return 250000;
    if (mode == 1 || mode == 2)
        return 0; /* Serial transmitter clock inputs are unconnected here. */
    return 4000000;
}

static unsigned transmitter_rate(const en_duart_t *duart, unsigned channel)
{
    static const unsigned baud[2][13] = {
        {50, 110, 134, 200, 300, 600, 1200, 1050, 2400, 4800, 7200, 9600, 38400},
        {75, 110, 134, 150, 300, 600, 1200, 2000, 2400, 4800, 1800, 9600, 19200}
    };
    unsigned select = duart->channel[channel].clock_select & 15;
    if (select < 13)
        return baud[duart->acr >> 7][select] * 4000000 / 3686400;
    if (select == 13)
        return counter_rate(duart) / ((duart->reload ? duart->reload : 1) * 32);
    return select == 14 ? 62500 : 1000000;
}

static double counter_period(const en_duart_t *duart, unsigned count)
{
    return count * ((double)EN_CPU_HZ / counter_rate(duart));
}

static void start_counter(en_duart_t *duart, uint64_t now)
{
    duart->half_period = false;
    duart->running = counter_rate(duart) != 0;
    if (duart->running)
        duart->deadline = now + counter_period(duart, duart->reload ? duart->reload : 1);
}

static void sync_duart(taito_en_t *en, uint64_t now)
{
    en_duart_t *duart = &en->duart;
    while (duart->running && duart->deadline <= now) {
        unsigned count = 0xffff;
        if (duart->acr & 0x40) {
            duart->half_period = !duart->half_period;
            if ((duart->opcr & 12) == 4)
                duart->opr ^= 8;
            count = duart->reload ? duart->reload : 1;
        } else if ((duart->opcr & 12) == 4) {
            duart->opr |= 8;
        }
        if (!duart->half_period)
            duart->isr |= DUART_READY;
        duart->deadline += counter_period(duart, count);
    }
    for (unsigned i = 0; i < 2; i++) {
        en_duart_channel_t *channel = &duart->channel[i];
        unsigned bit = 1u << (i * 4);
        if (channel->tx_enabled && channel->tx_deadline <= now)
            duart->isr |= bit;
        else
            duart->isr &= ~bit;
    }
}

static void update_irq(taito_en_t *en)
{
    bool pending = (en->duart.isr & en->duart.imr) != 0;
    if (!pending)
        en->duart.vector_read = false;
    m68k_set_irq(pending ? 6 : 0);
}

static int irq_ack(int level)
{
    if (level != 6 || !active_board)
        return M68K_INT_ACK_AUTOVECTOR;
    active_board->duart.vector_read = true;
    return active_board->duart.ivr;
}

static uint8_t duart_read(taito_en_t *en, unsigned reg, uint64_t now)
{
    en_duart_t *duart = &en->duart;
    sync_duart(en, now);
    en_duart_channel_t *channel = &duart->channel[reg >> 3];
    switch (reg) {
    case 0: case 8: {
        uint8_t mode = channel->mode[channel->second_mode];
        channel->second_mode = true;
        return mode;
    }
    case 1: case 9:
        return channel->tx_enabled && channel->tx_deadline <= now ? 0x0c : 0;
    case 3: case 11: return 0;
    case 4: return 0x0f;
    case 5: return duart->isr;
    case 6:
    case 7: {
        unsigned count = duart->running ?
            (unsigned)((duart->deadline - now) * counter_rate(duart) / EN_CPU_HZ) : 0;
        return reg == 6 ? count >> 8 : count;
    }
    case 12: return duart->ivr;
    case 13: return duart->vector_read ? 0xbf : 0xff;
    case 14:
        start_counter(duart, now);
        break;
    case 15:
        if (!(duart->acr & 0x40)) {
            duart->running = false;
            if ((duart->opcr & 12) == 4)
                duart->opr &= ~8;
        }
        duart->isr &= ~DUART_READY;
        update_irq(en);
        break;
    }
    return 0xff;
}

static void duart_write(taito_en_t *en, unsigned reg, uint8_t data, uint64_t now)
{
    en_duart_t *duart = &en->duart;
    sync_duart(en, now);
    unsigned index = reg >> 3;
    en_duart_channel_t *channel = &duart->channel[index];
    switch (reg) {
    case 0: case 8:
        channel->mode[channel->second_mode] = data;
        channel->second_mode = true;
        break;
    case 1: case 9: channel->clock_select = data; break;
    case 2: case 10:
        if ((data & 0x70) == 0x10)
            channel->second_mode = false;
        if ((data & 0x70) == 0x30 || (data & 0x08)) {
            channel->tx_enabled = false;
            channel->tx_deadline = 0;
        } else if (data & 0x04) {
            channel->tx_enabled = true;
        }
        break;
    case 3: case 11:
        if (channel->tx_enabled) {
            unsigned rate = transmitter_rate(duart, index);
            unsigned bits = 7 + (channel->mode[0] & 3);
            if ((channel->mode[0] & 0x18) != 0x10)
                bits++;
            channel->tx_deadline = rate ? now + bits * ((double)EN_CPU_HZ / rate) : INFINITY;
        }
        break;
    case 4: {
        bool mode_changed = ((duart->acr ^ data) & 0x40) != 0;
        duart->acr = data;
        if (mode_changed && (data & 0x40))
            start_counter(duart, now);
        else if (mode_changed || !counter_rate(duart))
            duart->running = false;
        break;
    }
    case 5: duart->imr = data; break;
    case 6: duart->reload = (duart->reload & 0x00ff) | (data << 8); break;
    case 7: duart->reload = (duart->reload & 0xff00) | data; break;
    case 12: duart->ivr = data; break;
    case 13: duart->opcr = data; break;
    case 14: duart->opr |= data; break;
    case 15: duart->opr &= ~data; break;
    }
    if (reg >= 14) {
        sync_audio(en, now);
        en->esp.halt_pin = (duart->opr & 0x40) == 0;
    }
    sync_duart(en, now);
    update_irq(en);
}

static void volume_write(taito_en_t *en, unsigned reg, uint8_t data)
{
    if (reg == 0) {
        en->volume_select = data & 31;
        return;
    }
    unsigned channel = en->volume_select & 3;
    unsigned latch = (en->volume_select & 0x1c) << 4 | (data & 63);
    en->volume_latch[channel] = latch;
    if (channel < 2)
        return;
    unsigned attenuation = (~latch) & 63;
    if (latch & 0x100)
        attenuation = 64;
    else if (latch & 0x80)
        attenuation = 0;
    unsigned percent = (latch & 0x40) ? (unsigned)(100 * pow(10.0, attenuation * -0.025)) : 0;
    en->gain[channel - 2] = percent / 32.0;
}

uint8_t en_dpram_read8(taito_en_t *en, unsigned offset)
{
    if (offset >= EN_DPRAM_SIZE)
        return 0xff;
    if (offset == 0x7fe)
        en->intl = false;
    return en->dpram[offset];
}

void en_dpram_write8(taito_en_t *en, unsigned offset, uint8_t data)
{
    if (offset >= EN_DPRAM_SIZE)
        return;
    if (offset == 0x7ff)
        en->intr = true;
    en->dpram[offset] = data;
}

static bool ram_address(unsigned address)
{
    return address < 0x040000 || address >= 0xff0000;
}

static unsigned read8(taito_en_t *en, unsigned address)
{
    address &= 0xffffff;
    if (ram_address(address))
        return en->ram[address & 0xffff];
    if (address >= 0xc00000 && address < 0xc80000)
        return en->program_rom[address - 0xb00000];
    if (address >= 0x140000 && address < 0x141000 && !(address & 1)) {
        unsigned index = (address - 0x140000) >> 1;
        if (index == 0x7ff)
            en->intr = false;
        return en->dpram[index];
    }
    if (address >= 0x200000 && address < 0x200020) {
        sync_audio(en, access_time(en));
        return (es5505_read(&en->otis, (address - 0x200000) >> 1) >>
                ((address & 1) ? 0 : 8)) & 255;
    }
    if (address >= 0x260000 && address < 0x260200 && (address & 1)) {
        sync_audio(en, access_time(en));
        return es5510_host_read(&en->esp, (address - 0x260000) >> 1);
    }
    if (address >= 0x280000 && address < 0x280020 && (address & 1))
        return duart_read(en, (address - 0x280000) >> 1, access_time(en));
    return 0xff;
}

static unsigned read16(taito_en_t *en, unsigned address)
{
    address &= 0xffffff;
    if (address >= 0x200000 && address < 0x200020) {
        sync_audio(en, access_time(en));
        return es5505_read(&en->otis, (address - 0x200000) >> 1);
    }
    unsigned hi = read8(en, address);
    return (hi << 8) | read8(en, address + 1);
}

static unsigned read32(taito_en_t *en, unsigned address)
{
    unsigned hi = read16(en, address);
    return (hi << 16) | read16(en, address + 2);
}

static void write_otis(taito_en_t *en, unsigned reg, uint16_t data, uint16_t mask)
{
    uint64_t now = access_time(en);
    sync_audio(en, now);
    unsigned before = en->otis.active;
    es5505_write(&en->otis, reg, data, mask);
    if (en->otis.active != before)
        en->next_native = now * EN_OUTPUT_HZ + native_period(en);
}

static void write8(taito_en_t *en, unsigned address, unsigned data)
{
    address &= 0xffffff;
    if (ram_address(address)) {
        en->ram[address & 0xffff] = data;
    } else if (address >= 0x140000 && address < 0x141000 && !(address & 1)) {
        unsigned index = (address - 0x140000) >> 1;
        if (index == 0x7fe)
            en->intl = true;
        en->dpram[index] = data;
    } else if (address >= 0x200000 && address < 0x200020) {
        unsigned shift = (address & 1) ? 0 : 8;
        write_otis(en, (address - 0x200000) >> 1, data << shift, 255u << shift);
    } else if (address >= 0x260000 && address < 0x260200 && (address & 1)) {
        sync_audio(en, access_time(en));
        es5510_host_write(&en->esp, (address - 0x260000) >> 1, data);
    } else if (address >= 0x280000 && address < 0x280020 && (address & 1)) {
        duart_write(en, (address - 0x280000) >> 1, data, access_time(en));
    } else if (address >= 0x300000 && address < 0x300040 && (address & 1)) {
        sync_audio(en, access_time(en));
        en->otis.bank[(address - 0x300000) >> 1] = data & 3;
    } else if (address >= 0x340000 && address < 0x340004 && !(address & 1)) {
        sync_audio(en, access_time(en));
        volume_write(en, (address - 0x340000) >> 1, data);
    }
}

static void write16(taito_en_t *en, unsigned address, unsigned data)
{
    address &= 0xffffff;
    if (address >= 0x200000 && address < 0x200020) {
        write_otis(en, (address - 0x200000) >> 1, data, 0xffff);
    } else {
        write8(en, address, (data >> 8) & 255);
        write8(en, address + 1, data & 255);
    }
}

static void write32(taito_en_t *en, unsigned address, unsigned data)
{
    write16(en, address, data >> 16);
    write16(en, address + 2, data & 65535);
}

static void write32_pd(taito_en_t *en, unsigned address, unsigned data)
{
    write16(en, address + 2, data & 65535);
    write16(en, address, data >> 16);
}

const en_musashi_bus_t en_musashi_bus = {
    read8, read16, read32, write8, write16, write32, write32_pd
};

taito_en_t *en_create(const uint8_t program_rom[EN_PROGRAM_ROM_SIZE],
                      const uint8_t sample_rom[EN_SAMPLE_ROM_SIZE])
{
    if (!program_rom || !sample_rom || active_board)
        return NULL;
    taito_en_t *en = calloc(1, sizeof *en);
    if (!en)
        return NULL;
    unsigned context_size = m68k_context_size();
    en->cpu_context = calloc(1, context_size);
    en->caller_context = malloc(context_size);
    if (!en->cpu_context || !en->caller_context) {
        en_destroy(en);
        return NULL;
    }

    m68k_get_context(en->caller_context);
    m68k_set_context(en->cpu_context);
    m68k_init();
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    m68k_set_int_ack_callback(irq_ack);
    m68k_get_context(en->cpu_context);
    m68k_set_context(en->caller_context);

    en->program_rom = program_rom;
    memcpy(en->ram, program_rom + 0x100000, 8);
    es5505_init(&en->otis, sample_rom);
    es5510_init(&en->esp);
    en->duart.ivr = 0x0f;
    en->reset = true;
    en->next_native = native_period(en);
    for (unsigned i = 0; i < 4; i++)
        en->volume_latch[i] = 0x7f;
    en->gain[0] = en->gain[1] = 100.0 / 32.0;
    return en;
}

void en_destroy(taito_en_t *en)
{
    if (en) {
        free(en->caller_context);
        free(en->cpu_context);
        free(en);
    }
}

void en_set_reset(taito_en_t *en, bool asserted)
{
    if (en->reset != asserted) {
        en->reset = asserted;
        en->reset_pending = !asserted;
        en->cpu_time = en->time;
    }
}

int en_run(taito_en_t *en, int cycles)
{
    if (cycles <= 0 || active_board)
        return 0;
    uint64_t end = en->time + cycles;
    if (!en->reset && en->cpu_time < end) {
        m68k_get_context(en->caller_context);
        m68k_set_context(en->cpu_context);
        active_board = en;
        if (en->reset_pending) {
            m68k_pulse_reset();
            en->cpu_time += m68k_execute(1); /* Consume Musashi's separate reset delay. */
            en->reset_pending = false;
        }
        while (en->cpu_time < end) {
            sync_duart(en, en->cpu_time);
            update_irq(en);
            uint64_t remaining = end - en->cpu_time;
            int slice = remaining < MAX_CPU_SLICE ? (int)remaining : MAX_CPU_SLICE;
            if (en->duart.running && en->duart.deadline < en->cpu_time + slice)
                slice = (int)ceil(en->duart.deadline - en->cpu_time);
            if (rg_prof_on) {
                unsigned long long t0 = rg_prof_now();
                en->cpu_time += m68k_execute(slice);
                rg_prof_ns[2] += rg_prof_now() - t0;
            } else {
                en->cpu_time += m68k_execute(slice);
            }
        }
        m68k_get_context(en->cpu_context);
        active_board = NULL;
        m68k_set_context(en->caller_context);
    }
    sync_duart(en, end);
    {
        unsigned long long t0 = rg_prof_on ? rg_prof_now() : 0;
        sync_audio(en, end);
        if (rg_prof_on) rg_prof_ns[3] += rg_prof_now() - t0;
    }
    en->time = end;
    return cycles;
}

int en_audio_pending(const taito_en_t *en) { return (int)en->audio_count; }

int en_render(taito_en_t *en, int16_t *stereo, int frames)
{
    if (frames <= 0 || !en->audio_count)
        return 0;
    unsigned count = (unsigned)frames < en->audio_count ? (unsigned)frames : en->audio_count;
    unsigned head = AUDIO_CAPACITY - en->audio_read;
    if (head > count)
        head = count;
    memcpy(stereo, en->audio[en->audio_read], head * sizeof en->audio[0]);
    memcpy(stereo + 2 * head, en->audio[0], (count - head) * sizeof en->audio[0]);
    en->audio_read = (en->audio_read + count) % AUDIO_CAPACITY;
    en->audio_count -= count;
    return count;
}
