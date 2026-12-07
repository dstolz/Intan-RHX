//------------------------------------------------------------------------------
//
//  Intan Technologies RHX Data Acquisition Software
//  Version 3.5.2
//
//  Copyright (c) 2020-2026 Intan Technologies
//
//  This file is part of the Intan Technologies RHX Data Acquisition Software.
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published
//  by the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
//  This software is provided 'as-is', without any express or implied warranty.
//  In no event will the authors be held liable for any damages arising from
//  the use of this software.
//
//  See <https://www.intantech.com> for documentation and product information.
//
//------------------------------------------------------------------------------

#ifndef DISPLAYREFERENCECALCULATOR_H
#define DISPLAYREFERENCECALCULATOR_H

#include <cstdint>
#include <vector>
#include <QElapsedTimer>
#include "waveformfifo.h"

class SystemState;

// Display-only common reference (fork addition). Calculates, for the main waveform display, the reference that
// SystemState::commonReferenceDisplay asks for: the average or median, at each sample, of the enabled amplifier
// channels on all ports or on one port. WaveformDisplayManager subtracts it from the amplifier waveforms it loads.
//
// Everything here reads the waveform FIFO through the display reader and writes only to its own buffers: the data
// in the FIFO, and so the saved data and all other readers, are not changed. The reference is calculated from the
// waveforms as they are in the FIFO, i.e. after filtering, separately for the wideband, lowpass and highpass
// waveforms.
//
// If the common reference was already subtracted in the data pipeline (SystemState::commonReferenceInPipeline),
// this class does nothing, as the waveforms in the FIFO are referenced already.
class DisplayReferenceCalculator
{
public:
    explicit DisplayReferenceCalculator(SystemState* state_);

    // Call once before each load of display data. newData is true if the load brings in new data while running
    // (as opposed to a reload from the FIFO's memory); secondsOfNewData is the duration of that new data. Returns
    // true if the reference that will be subtracted differs from that of the previous load (turned on or off, or
    // another scope, method, or set of channels), in which case waveforms that are already on screen are stale.
    bool beginLoad(bool newData, double secondsOfNewData);

    // True if a reference is subtracted in the load that beginLoad() started.
    bool isActive() const { return active; }

    // The reference for the amplifier channel with GPU waveform index waveformIndex, for numSamples samples from
    // time index startTime of the display reader, in ADC steps (0.195 uV). The pointer is valid until the next call
    // to beginLoad(). Returns nullptr if no reference applies to this channel, or if the samples cannot be read.
    const int* reference(const WaveformFifo* waveformFifo, int waveformIndex, GpuWaveformType waveformType,
                         int startTime, int numSamples);

    // Copy numSamples raw samples of one amplifier waveform, from time index startTime of the display reader, to
    // dest. Samples that cannot be read are set to 32768 (zero volts), for which reference() gives zero.
    void readRaw(const WaveformFifo* waveformFifo, GpuWaveformAddress waveformAddress, int startTime, int numSamples,
                 uint16_t* dest) const;

    // Forget the channel lists (e.g., after the set of channels changed).
    void invalidate() { membersValid = false; }

private:
    SystemState* state;

    static constexpr int NumBands = 3;        // Wideband, lowpass, highpass
    static constexpr int ChunkSamples = 1024; // Samples read from the FIFO at a time

    struct Group {
        std::vector<GpuWaveformAddress> members[NumBands];  // Enabled amplifier channels the reference is made from
    };
    struct CacheEntry {
        int group;
        int band;
        int startTime;
        int numSamples;
        std::vector<int> reference;
    };

    bool active;
    bool allPorts;
    bool useMedian;
    quint64 signature;      // Of the settings and channels that determine the reference
    bool signatureValid;

    bool membersValid;
    const WaveformFifo* membersFifo;
    std::vector<Group> groups;
    std::vector<int> groupOfWaveformIndex;  // -1 = no reference

    std::vector<CacheEntry> cache;  // References calculated in this load
    std::vector<uint16_t> chunkBuffer;
    std::vector<int> medianBuffer;

    // Protection against a display that cannot keep up
    QElapsedTimer timer;
    qint64 usedNsec;
    bool lastLoadWasNewData;
    double lastSecondsOfNewData;
    int overloadCount;

    quint64 calculateSignature() const;
    void buildMembers(const WaveformFifo* waveformFifo);
    void calculate(const WaveformFifo* waveformFifo, const std::vector<GpuWaveformAddress>& members, int startTime,
                   int numSamples, std::vector<int>& reference);
    static int bandIndex(GpuWaveformType waveformType);
};

#endif // DISPLAYREFERENCECALCULATOR_H
