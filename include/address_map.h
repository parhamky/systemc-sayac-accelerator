#ifndef FINAL_ADDRESS_MAP_H
#define FINAL_ADDRESS_MAP_H

/*
 * Authoritative 16-bit SAYAC word-address map.
 *
 * This header is intentionally valid C and C++ so the SystemC models and the
 * actual processor-management C programs consume the same addresses and bit
 * definitions.
 */

#define SAYAC_MEMORY_BASE              0x0000U
#define SAYAC_MEMORY_WORDS             0xB000U

#define SAYAC_MMA_BASE                 0xB000U
#define SAYAC_MMA_RANGE                0x0008U
#define SAYAC_LEGACY_DMA_BASE          0xB008U
#define SAYAC_LEGACY_DMA_RANGE         0x0008U
#define SAYAC_PIC_BASE                 0xB010U
#define SAYAC_PIC_RANGE                0x0008U

#define SAYAC_FIR_DMA_BASE             0xB018U
#define SAYAC_FIR_DMA_RANGE            0x0004U
#define SAYAC_FIR_BASE                 0xB01CU
#define SAYAC_FIR_RANGE                0x0024U

#define SAYAC_COEFFICIENT_MEMORY_BASE  0x0000U
#define SAYAC_AUDIO_MEMORY_BASE        0x0100U

/* FIR register offsets and bits. */
#define SAYAC_FIR_CONTROL              0x00U
#define SAYAC_FIR_STATUS               0x01U
#define SAYAC_FIR_SAMPLE_COUNT         0x02U
#define SAYAC_FIR_COEFFICIENT_BASE     0x04U
#define SAYAC_FIR_START                (1U << 0U)
#define SAYAC_FIR_CLEAR_HISTORY        (1U << 1U)
#define SAYAC_FIR_STATUS_BUSY          (1U << 0U)
#define SAYAC_FIR_STATUS_DONE          (1U << 1U)
#define SAYAC_FIR_STATUS_ERROR         (1U << 2U)
#define SAYAC_FIR_STATUS_IRQ_PENDING   (1U << 3U)

/* FIR-DMA register offsets and Config/Status bits. */
#define SAYAC_FIR_DMA_BASE_ADDRESS         0x00U
#define SAYAC_FIR_DMA_CONFIG               0x01U
#define SAYAC_FIR_DMA_STATUS               0x02U
#define SAYAC_FIR_DMA_TRANSFERRED          0x03U
#define SAYAC_FIR_DMA_ENABLE               (1U << 0U)
#define SAYAC_FIR_DMA_FIR_TO_MEMORY        (1U << 1U)
#define SAYAC_FIR_DMA_BURST_SIZE_SHIFT     2U
#define SAYAC_FIR_DMA_BURST_SIZE_MASK      (0xFU << SAYAC_FIR_DMA_BURST_SIZE_SHIFT)
#define SAYAC_FIR_DMA_BURST_COUNT_SHIFT    6U
#define SAYAC_FIR_DMA_BURST_COUNT_MASK     (0x1FFU << SAYAC_FIR_DMA_BURST_COUNT_SHIFT)
#define SAYAC_FIR_DMA_INTERRUPT_ENABLE     (1U << 15U)
#define SAYAC_FIR_DMA_STATUS_BUSY          (1U << 0U)
#define SAYAC_FIR_DMA_STATUS_DONE          (1U << 1U)
#define SAYAC_FIR_DMA_STATUS_FIR_TO_MEMORY (1U << 2U)
#define SAYAC_FIR_DMA_STATUS_ERROR         (1U << 3U)
#define SAYAC_FIR_DMA_STATUS_IRQ_PENDING   (1U << 4U)

#define SAYAC_FIR_TAPS                 31U
#define SAYAC_FIR_CHUNK_SAMPLES        512U

#endif
