#ifndef FINAL_ADDRESS_MAP_HPP
#define FINAL_ADDRESS_MAP_HPP

#include <cstddef>
#include <cstdint>

#include "address_map.h"

namespace final_project {

// The SAYAC-compatible bus uses a 16-bit word address space.
constexpr std::uint32_t kMemoryBase = SAYAC_MEMORY_BASE;
constexpr std::uint32_t kMemoryWords = SAYAC_MEMORY_WORDS;

constexpr std::uint32_t kCoefficientMemoryBase =
    SAYAC_COEFFICIENT_MEMORY_BASE;
// Reserved low-RAM regions used by the integration tests to run the existing
// SAYAC DMA/MMA datapath without overlapping coefficients or audio.
constexpr std::uint32_t kLegacyMmaInputBase = 0x0040U;
constexpr std::uint32_t kLegacyMmaIntermediateBase = 0x0080U;
constexpr std::uint32_t kLegacyMmaFinalOutputBase = 0x00A0U;
constexpr std::uint32_t kAudioMemoryBase = SAYAC_AUDIO_MEMORY_BASE;

constexpr std::size_t kLegacyMmaStage1InputWords = 8U;   // 2x2 + 2x2
constexpr std::size_t kLegacyMmaStage1OutputWords = 4U;  // 2x2
constexpr std::size_t kLegacyMmaStage2InputWords = 6U;   // 2x2 + 2x1
constexpr std::size_t kLegacyMmaFinalOutputWords = 2U;   // 2x1

static_assert(kCoefficientMemoryBase + 31U <= kLegacyMmaInputBase,
              "coefficient and legacy-MMA inputs must not overlap");
static_assert(kLegacyMmaInputBase + kLegacyMmaStage1InputWords <=
                  kLegacyMmaIntermediateBase,
              "legacy-MMA stage-one input must fit its reserved range");
static_assert(kLegacyMmaIntermediateBase + kLegacyMmaStage2InputWords <=
                  kLegacyMmaFinalOutputBase,
              "legacy-MMA intermediate data must fit its reserved range");
static_assert(kLegacyMmaFinalOutputBase + kLegacyMmaFinalOutputWords <=
                  kAudioMemoryBase,
              "legacy-MMA result must not overlap audio");

// Final 16-bit memory map shared by the wired reference and the final
// abstract-channel system.
constexpr std::uint32_t kMmaBase = SAYAC_MMA_BASE;
constexpr std::uint32_t kMmaRange = SAYAC_MMA_RANGE;
constexpr std::uint32_t kLegacyDmaBase = SAYAC_LEGACY_DMA_BASE;
constexpr std::uint32_t kLegacyDmaRange = SAYAC_LEGACY_DMA_RANGE;
constexpr std::uint32_t kPicBase = SAYAC_PIC_BASE;
constexpr std::uint32_t kPicRange = SAYAC_PIC_RANGE;
constexpr std::uint32_t kFirDmaBase = SAYAC_FIR_DMA_BASE;
constexpr std::uint32_t kFirDmaRange = SAYAC_FIR_DMA_RANGE;
constexpr std::uint32_t kFirBase = SAYAC_FIR_BASE;
constexpr std::uint32_t kFirRange = SAYAC_FIR_RANGE;

constexpr std::uint32_t kMemoryEnd = kMemoryBase + kMemoryWords;
constexpr std::uint32_t kMmaEnd = kMmaBase + kMmaRange;
constexpr std::uint32_t kLegacyDmaEnd =
    kLegacyDmaBase + kLegacyDmaRange;
constexpr std::uint32_t kPicEnd = kPicBase + kPicRange;
constexpr std::uint32_t kFirEnd = kFirBase + kFirRange;
constexpr std::uint32_t kFirDmaEnd = kFirDmaBase + kFirDmaRange;

static_assert(kMemoryEnd == kMmaBase,
              "RAM must end where the original SAYAC peripherals begin");
static_assert(kMmaEnd == kLegacyDmaBase,
              "MMA and legacy-DMA ranges must be adjacent");
static_assert(kLegacyDmaEnd == kPicBase,
              "legacy-DMA and PIC ranges must be adjacent");
static_assert(kPicEnd == kFirDmaBase,
              "new FIR DMA must follow the PIC range");
static_assert(kFirDmaEnd == kFirBase,
              "new FIR must follow its dedicated DMA");
static_assert(kFirEnd <= 0x10000U,
              "the memory map must fit the 16-bit word address space");

namespace fir_register {
constexpr std::uint32_t kControl = SAYAC_FIR_CONTROL;
constexpr std::uint32_t kStatus = SAYAC_FIR_STATUS;
constexpr std::uint32_t kSampleCount = SAYAC_FIR_SAMPLE_COUNT;
constexpr std::uint32_t kCoefficientBase = SAYAC_FIR_COEFFICIENT_BASE;
constexpr std::uint16_t kStart = SAYAC_FIR_START;
constexpr std::uint16_t kClearHistory = SAYAC_FIR_CLEAR_HISTORY;
constexpr std::uint16_t kStatusBusy = SAYAC_FIR_STATUS_BUSY;
constexpr std::uint16_t kStatusDone = SAYAC_FIR_STATUS_DONE;
constexpr std::uint16_t kStatusError = SAYAC_FIR_STATUS_ERROR;
constexpr std::uint16_t kStatusIrqPending = SAYAC_FIR_STATUS_IRQ_PENDING;
}  // namespace fir_register

namespace fir_dma_register {
constexpr std::uint32_t kBaseAddress = SAYAC_FIR_DMA_BASE_ADDRESS;
constexpr std::uint32_t kConfig = SAYAC_FIR_DMA_CONFIG;
constexpr std::uint32_t kStatus = SAYAC_FIR_DMA_STATUS;
constexpr std::uint32_t kTransferred = SAYAC_FIR_DMA_TRANSFERRED;
constexpr std::uint16_t kEnable = SAYAC_FIR_DMA_ENABLE;
constexpr std::uint16_t kFirToMemory = SAYAC_FIR_DMA_FIR_TO_MEMORY;
constexpr std::uint16_t kBurstSizeShift =
    SAYAC_FIR_DMA_BURST_SIZE_SHIFT;
constexpr std::uint16_t kBurstSizeMask = SAYAC_FIR_DMA_BURST_SIZE_MASK;
constexpr std::uint16_t kBurstCountShift =
    SAYAC_FIR_DMA_BURST_COUNT_SHIFT;
constexpr std::uint16_t kBurstCountMask = SAYAC_FIR_DMA_BURST_COUNT_MASK;
constexpr std::uint16_t kInterruptEnable =
    SAYAC_FIR_DMA_INTERRUPT_ENABLE;
constexpr std::uint16_t kStatusBusy = SAYAC_FIR_DMA_STATUS_BUSY;
constexpr std::uint16_t kStatusDone = SAYAC_FIR_DMA_STATUS_DONE;
constexpr std::uint16_t kStatusFirToMemory =
    SAYAC_FIR_DMA_STATUS_FIR_TO_MEMORY;
constexpr std::uint16_t kStatusError = SAYAC_FIR_DMA_STATUS_ERROR;
constexpr std::uint16_t kStatusIrqPending =
    SAYAC_FIR_DMA_STATUS_IRQ_PENDING;
}  // namespace fir_dma_register

constexpr std::size_t kFirTapCount = SAYAC_FIR_TAPS;
constexpr std::size_t kChunkSamples = SAYAC_FIR_CHUNK_SAMPLES;
constexpr std::size_t kFifoDepth = kChunkSamples;
constexpr std::size_t kSourceAudioSamples = 22050U;  // 0.5 s at 44.1 kHz
constexpr std::size_t kAudioWindowSamples =
    kMemoryWords - kAudioMemoryBase;

static_assert(kAudioWindowSamples == 44800U,
              "the B000 peripheral map leaves 44,800 audio words");
static_assert(kAudioMemoryBase + 2U * kSourceAudioSamples <= kMmaBase,
              "the in-place 0.5x result must remain below 0xB000");

}  // namespace final_project

#endif
