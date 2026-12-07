// Sketch-O-Tron — which ESP-IDF libraries this firmware was compiled for
// (ADR-000225, REQ-CHAT-20261206-007).
//
// The Arduino framework's ESP-IDF libraries are either the ones it ships or
// ones compiled again by firmware/sdk_build.py with some of its items
// (512-byte FAT sectors, no buffer in every open file, Bluetooth off,
// smaller TCP windows, fewer sockets, two smaller task stacks). Both give a
// firmware.bin for the same board, and `pio run -t upload` always writes the
// one with the shipped libraries: without a name in the image nobody can say
// afterwards which is on a board.
//
// The name is made from the values of the sdkconfig.h this file is compiled
// with, which are the libraries' own. The keys, the options and the values
// are those of ITEMS in firmware/sdk_build.py: its tests compile this header
// against every item's settings and compare
// (firmware/tests/test_sdk_build.py), and the tool looks for libraryMarker()
// in every image it builds or uploads.
#pragma once

#include "sdkconfig.h"

// An item is 1 when every option of it has the item's value and 0 when every
// option has the shipped value. Anything else also sets SOT_LIB_OTHER:
// libraries made with settings the tool does not know.
#if defined(CONFIG_WL_SECTOR_SIZE_512) && !defined(CONFIG_WL_SECTOR_SIZE_4096) && CONFIG_WL_SECTOR_SIZE == 512
#define SOT_LIB_FAT_SECTOR 1
#elif !defined(CONFIG_WL_SECTOR_SIZE_512) && defined(CONFIG_WL_SECTOR_SIZE_4096) && CONFIG_WL_SECTOR_SIZE == 4096
#define SOT_LIB_FAT_SECTOR 0
#else
#define SOT_LIB_FAT_SECTOR 0
#define SOT_LIB_OTHER_FAT_SECTOR 1
#endif

#if !defined(CONFIG_FATFS_PER_FILE_CACHE)
#define SOT_LIB_FAT_CACHE 1
#else
#define SOT_LIB_FAT_CACHE 0
#endif

#if !defined(CONFIG_BT_ENABLED) && !defined(CONFIG_BT_BLUEDROID_ENABLED) && !defined(CONFIG_BT_CONTROLLER_ENABLED)
#define SOT_LIB_BT 1
#elif defined(CONFIG_BT_ENABLED) && defined(CONFIG_BT_BLUEDROID_ENABLED) && defined(CONFIG_BT_CONTROLLER_ENABLED)
#define SOT_LIB_BT 0
#else
#define SOT_LIB_BT 0
#define SOT_LIB_OTHER_BT 1
#endif

#if CONFIG_LWIP_TCP_SND_BUF_DEFAULT == 2920 && CONFIG_LWIP_TCP_WND_DEFAULT == 2920
#define SOT_LIB_LWIP_WINDOWS 1
#elif CONFIG_LWIP_TCP_SND_BUF_DEFAULT == 5744 && CONFIG_LWIP_TCP_WND_DEFAULT == 5760
#define SOT_LIB_LWIP_WINDOWS 0
#else
#define SOT_LIB_LWIP_WINDOWS 0
#define SOT_LIB_OTHER_LWIP_WINDOWS 1
#endif

#if CONFIG_LWIP_MAX_SOCKETS == 4
#define SOT_LIB_SOCKETS 1
#elif CONFIG_LWIP_MAX_SOCKETS == 16
#define SOT_LIB_SOCKETS 0
#else
#define SOT_LIB_SOCKETS 0
#define SOT_LIB_OTHER_SOCKETS 1
#endif

#if CONFIG_ESP_TIMER_TASK_STACK_SIZE == 3584
#define SOT_LIB_TIMER_STACK 1
#elif CONFIG_ESP_TIMER_TASK_STACK_SIZE == 8192
#define SOT_LIB_TIMER_STACK 0
#else
#define SOT_LIB_TIMER_STACK 0
#define SOT_LIB_OTHER_TIMER_STACK 1
#endif

#if CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE == 1024
#define SOT_LIB_EVENT_STACK 1
#elif CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE == 2048
#define SOT_LIB_EVENT_STACK 0
#else
#define SOT_LIB_EVENT_STACK 0
#define SOT_LIB_OTHER_EVENT_STACK 1
#endif

#if defined(SOT_LIB_OTHER_FAT_SECTOR) || defined(SOT_LIB_OTHER_BT) || defined(SOT_LIB_OTHER_LWIP_WINDOWS) || defined(SOT_LIB_OTHER_SOCKETS) || \
    defined(SOT_LIB_OTHER_TIMER_STACK) || defined(SOT_LIB_OTHER_EVENT_STACK)
#define SOT_LIB_OTHER 1
#else
#define SOT_LIB_OTHER 0
#endif

#define SOT_LIB_COUNT (SOT_LIB_FAT_SECTOR + SOT_LIB_FAT_CACHE + SOT_LIB_BT + SOT_LIB_LWIP_WINDOWS + SOT_LIB_SOCKETS + SOT_LIB_TIMER_STACK + SOT_LIB_EVENT_STACK)
#define SOT_LIB_ITEMS 7

// Each item's key after `lead` when the item is in the libraries, nothing otherwise.
#if SOT_LIB_FAT_SECTOR
#define SOT_LIB_KEY_FAT_SECTOR(lead) lead "fat-sector"
#else
#define SOT_LIB_KEY_FAT_SECTOR(lead)
#endif
#if SOT_LIB_FAT_CACHE
#define SOT_LIB_KEY_FAT_CACHE(lead) lead "fat-cache"
#else
#define SOT_LIB_KEY_FAT_CACHE(lead)
#endif
#if SOT_LIB_BT
#define SOT_LIB_KEY_BT(lead) lead "bt"
#else
#define SOT_LIB_KEY_BT(lead)
#endif
#if SOT_LIB_LWIP_WINDOWS
#define SOT_LIB_KEY_LWIP_WINDOWS(lead) lead "lwip-windows"
#else
#define SOT_LIB_KEY_LWIP_WINDOWS(lead)
#endif
#if SOT_LIB_SOCKETS
#define SOT_LIB_KEY_SOCKETS(lead) lead "sockets"
#else
#define SOT_LIB_KEY_SOCKETS(lead)
#endif
#if SOT_LIB_TIMER_STACK
#define SOT_LIB_KEY_TIMER_STACK(lead) lead "timer-stack"
#else
#define SOT_LIB_KEY_TIMER_STACK(lead)
#endif
#if SOT_LIB_EVENT_STACK
#define SOT_LIB_KEY_EVENT_STACK(lead) lead "event-stack"
#else
#define SOT_LIB_KEY_EVENT_STACK(lead)
#endif
#if SOT_LIB_OTHER
#define SOT_LIB_KEY_OTHER(lead) lead "other"
#else
#define SOT_LIB_KEY_OTHER(lead)
#endif
// The keys in the tool's order, each after `lead`.
#define SOT_LIB_KEYS(lead) \
    SOT_LIB_KEY_FAT_SECTOR(lead) SOT_LIB_KEY_FAT_CACHE(lead) SOT_LIB_KEY_BT(lead) SOT_LIB_KEY_LWIP_WINDOWS(lead) \
    SOT_LIB_KEY_SOCKETS(lead) SOT_LIB_KEY_TIMER_STACK(lead) SOT_LIB_KEY_EVENT_STACK(lead) SOT_LIB_KEY_OTHER(lead)

namespace sot {

// One constant in the image, found there by firmware/sdk_build.py:
// "sot-libraries:;" for the shipped libraries, "sot-libraries: fat-sector bt;"
// for these two items, " other" at the end for settings of neither kind.
inline const char* libraryMarker() { return "sot-libraries:" SOT_LIB_KEYS(" ") ";"; }

// The name firmware/sdk_build.py gives the same libraries: "stock" (the
// shipped ones, also when they were only compiled again), "all", or the keys
// joined by '+'.
inline const char* libraryName() {
#if SOT_LIB_COUNT == 0 && !SOT_LIB_OTHER
    return "stock";
#elif SOT_LIB_COUNT == SOT_LIB_ITEMS && !SOT_LIB_OTHER
    return "all";
#else
    return &("" SOT_LIB_KEYS("+"))[1];
#endif
}

}  // namespace sot
