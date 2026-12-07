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

#include <algorithm>
#include <cmath>
#include "systemstate.h"
#include "signalsources.h"
#include "channel.h"
#include "displayreferencecalculator.h"

// While running, the display loop must keep up with the incoming data: if it falls behind, the waveform FIFO fills
// and data can be lost. If calculating the reference takes more than OverloadFraction of the duration of the new
// data for OverloadRefreshes display refreshes in a row, the display-only reference is turned off.
static const double OverloadFraction = 0.3;
static const int OverloadRefreshes = 10;

DisplayReferenceCalculator::DisplayReferenceCalculator(SystemState* state_) :
    state(state_),
    active(false),
    allPorts(true),
    useMedian(false),
    signature(0),
    signatureValid(false),
    membersValid(false),
    membersFifo(nullptr),
    usedNsec(0),
    lastLoadWasNewData(false),
    lastSecondsOfNewData(0.0),
    overloadCount(0)
{
}

int DisplayReferenceCalculator::bandIndex(GpuWaveformType waveformType)
{
    switch (waveformType) {
    case GpuWaveformWideband: return 0;
    case GpuWaveformLowpass: return 1;
    case GpuWaveformHighpass: return 2;
    default: return -1;
    }
}

bool DisplayReferenceCalculator::beginLoad(bool newData, double secondsOfNewData)
{
    // Did calculating the reference take too long in the previous load?
    if (active && lastLoadWasNewData && lastSecondsOfNewData > 0.0) {
        if ((double) usedNsec > OverloadFraction * 1.0e9 * lastSecondsOfNewData) {
            ++overloadCount;
        } else {
            overloadCount = 0;
        }
        if (overloadCount >= OverloadRefreshes) {
            overloadCount = 0;
            state->commonReferenceDisplayOverloaded = true;
            state->commonReferenceDisplay->setValue(false);  // Only marks a state change as pending; nothing is redrawn here.
        }
    } else if (!active) {
        overloadCount = 0;
    }
    usedNsec = 0;
    lastLoadWasNewData = newData;
    lastSecondsOfNewData = secondsOfNewData;

    cache.clear();

    active = state->commonReferenceDisplay->getValue() && !state->commonReferenceInPipeline;
    allPorts = state->commonReferenceScope->getValue() != "Port";
    useMedian = state->commonReferenceMethod->getValue() == "Median";

    const quint64 newSignature = calculateSignature();
    const bool changed = !signatureValid || newSignature != signature;
    signature = newSignature;
    signatureValid = true;
    if (changed) membersValid = false;
    return changed;
}

// A number that changes when the reference changes: when it is turned on or off, or (if it is on) when the scope,
// the method, or the set of enabled amplifier channels changes.
quint64 DisplayReferenceCalculator::calculateSignature() const
{
    if (!active) return 0;

    quint64 h = 1469598103934665603ull;  // FNV-1a
    auto mix = [&h](quint64 value) { h = (h ^ value) * 1099511628211ull; };
    mix(allPorts ? 1 : 2);
    mix(useMedian ? 1 : 2);
    const SignalSources* signalSources = state->signalSources;
    for (int port = 0; port < signalSources->numPortGroups(); ++port) {
        SignalGroup* group = signalSources->portGroupByIndex(port);
        if (!group) continue;
        const int numAmplifierChannels = group->numChannels(AmplifierSignal);
        mix((quint64) numAmplifierChannels + 3);
        for (int i = 0; i < numAmplifierChannels; ++i) {
            Channel* channel = group->channelByIndex(i);
            mix((channel && channel->isEnabled()) ? 1 : 2);
        }
    }
    return h | 1;  // Never zero, which stands for 'no reference'.
}

void DisplayReferenceCalculator::buildMembers(const WaveformFifo* waveformFifo)
{
    groups.clear();
    groupOfWaveformIndex.clear();

    const SignalSources* signalSources = state->signalSources;
    const int numPorts = signalSources->numPortGroups();
    groups.resize(allPorts ? 1 : std::max(numPorts, 1));

    for (int port = 0; port < numPorts; ++port) {
        SignalGroup* group = signalSources->portGroupByIndex(port);
        if (!group) continue;
        const int groupIndex = allPorts ? 0 : port;
        for (int i = 0; i < group->numChannels(AmplifierSignal); ++i) {
            Channel* channel = group->channelByIndex(i);
            if (!channel || channel->getSignalType() != AmplifierSignal) continue;
            // As in the data pipeline's software reference, a channel that is not enabled is not referenced and is
            // not part of a reference.
            if (!channel->isEnabled()) continue;
            const std::string name = channel->getNativeNameString();
            const GpuWaveformAddress wide = waveformFifo->getGpuWaveformAddress(name + "|WIDE");
            const GpuWaveformAddress low = waveformFifo->getGpuWaveformAddress(name + "|LOW");
            const GpuWaveformAddress high = waveformFifo->getGpuWaveformAddress(name + "|HIGH");
            if (wide.waveformIndex < 0 || low.waveformIndex != wide.waveformIndex || high.waveformIndex != wide.waveformIndex ||
                    wide.waveformType != GpuWaveformWideband || low.waveformType != GpuWaveformLowpass ||
                    high.waveformType != GpuWaveformHighpass) {
                continue;
            }
            if (wide.waveformIndex >= (int) groupOfWaveformIndex.size()) {
                groupOfWaveformIndex.resize(wide.waveformIndex + 1, -1);
            }
            groupOfWaveformIndex[wide.waveformIndex] = groupIndex;
            groups[groupIndex].members[0].push_back(wide);
            groups[groupIndex].members[1].push_back(low);
            groups[groupIndex].members[2].push_back(high);
        }
    }
    membersFifo = waveformFifo;
    membersValid = true;
}

const int* DisplayReferenceCalculator::reference(const WaveformFifo* waveformFifo, int waveformIndex,
                                                 GpuWaveformType waveformType, int startTime, int numSamples)
{
    if (!active || !waveformFifo || numSamples <= 0) return nullptr;
    const int band = bandIndex(waveformType);
    if (band < 0) return nullptr;

    timer.start();
    if (!membersValid || membersFifo != waveformFifo) buildMembers(waveformFifo);

    const int* result = nullptr;
    if (waveformIndex >= 0 && waveformIndex < (int) groupOfWaveformIndex.size() && groupOfWaveformIndex[waveformIndex] >= 0) {
        const int group = groupOfWaveformIndex[waveformIndex];
        for (const CacheEntry& entry : cache) {
            if (entry.group == group && entry.band == band && entry.startTime == startTime && entry.numSamples == numSamples) {
                result = entry.reference.data();
                break;
            }
        }
        // Samples older than the FIFO's memory cannot be read.
        if (!result && !groups[group].members[band].empty() &&
                startTime >= -waveformFifo->numWordsInMemory(WaveformFifo::ReaderDisplay)) {
            cache.emplace_back();
            CacheEntry& entry = cache.back();
            entry.group = group;
            entry.band = band;
            entry.startTime = startTime;
            entry.numSamples = numSamples;
            calculate(waveformFifo, groups[group].members[band], startTime, numSamples, entry.reference);
            result = entry.reference.data();
        }
    }
    usedNsec += timer.nsecsElapsed();
    return result;
}

// The arithmetic here is the same as in SoftwareReferenceProcessor (the data pipeline's software reference), so that
// the display-only reference of a waveform equals what the pipeline would have calculated from the same samples.
void DisplayReferenceCalculator::calculate(const WaveformFifo* waveformFifo, const std::vector<GpuWaveformAddress>& members,
                                           int startTime, int numSamples, std::vector<int>& reference)
{
    const int numMembers = (int) members.size();
    reference.assign(numSamples, 0);
    chunkBuffer.resize((size_t) ChunkSamples * numMembers);
    if (useMedian) medianBuffer.resize(numMembers);
    const double oneOverN = 1.0 / (double) numMembers;

    for (int done = 0; done < numSamples; done += ChunkSamples) {
        const int n = std::min(ChunkSamples, numSamples - done);
        // If the FIFO cannot provide these samples it leaves the buffer as it is: a value of 32768 is zero volts.
        std::fill(chunkBuffer.begin(), chunkBuffer.begin() + (size_t) n * numMembers, (uint16_t) 32768);
        waveformFifo->copyGpuAmplifierDataArrayRaw(WaveformFifo::ReaderDisplay, chunkBuffer.data(), members,
                                                   startTime + done, n);
        const uint16_t* p = chunkBuffer.data();
        if (!useMedian) {
            for (int t = 0; t < n; ++t) {
                int sum = 0;
                for (int j = 0; j < numMembers; ++j) {
                    sum += ((int) p[j]) - 32768;
                }
                reference[done + t] = (int) round(((double) sum) * oneOverN);
                p += numMembers;
            }
        } else {
            const int mid = numMembers / 2;
            const bool isOdd = numMembers % 2;
            for (int t = 0; t < n; ++t) {
                for (int j = 0; j < numMembers; ++j) {
                    medianBuffer[j] = ((int) p[j]) - 32768;
                }
                std::nth_element(medianBuffer.begin(), medianBuffer.begin() + mid, medianBuffer.end());
                if (isOdd) {
                    reference[done + t] = medianBuffer[mid];
                } else {
                    const int lower = *std::max_element(medianBuffer.begin(), medianBuffer.begin() + mid);
                    reference[done + t] = (lower + medianBuffer[mid]) / 2;
                }
                p += numMembers;
            }
        }
    }
}

// Reads in the same pieces as calculate(), so that a piece that cannot be read is zero here and has a zero reference.
void DisplayReferenceCalculator::readRaw(const WaveformFifo* waveformFifo, GpuWaveformAddress waveformAddress,
                                         int startTime, int numSamples, uint16_t* dest) const
{
    std::fill(dest, dest + numSamples, (uint16_t) 32768);
    for (int done = 0; done < numSamples; done += ChunkSamples) {
        const int n = std::min(ChunkSamples, numSamples - done);
        waveformFifo->copyGpuAmplifierDataRaw(WaveformFifo::ReaderDisplay, dest + done, waveformAddress, startTime + done, n);
    }
}
