#ifndef RTSYNC_COMMON_H
#define RTSYNC_COMMON_H

/**
 * @file rtsync_common.h
 * @brief Conventions shared by every librtsync component.
 *
 * - Every function returns 0 on success, or a positive errno value on failure.
 * - Objects are opaque: created with rtsync_X_create(), freed with rtsync_X_destroy().
 * - All memory is allocated in create(); runtime calls never malloc/free.
 * - Timeouts are relative, in milliseconds.
 * - With RTSYNC_NO_WAIT, a semaphore/queue/pool call that would block returns
 *   EAGAIN immediately.
 */

#include <errno.h>
#include <stdint.h>

/** Do not wait at all. */
#define RTSYNC_NO_WAIT 0u

/** Wait without any time limit. */
#define RTSYNC_WAIT_FOREVER UINT32_MAX

#endif
