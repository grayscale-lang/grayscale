/*
 * channels.h — Public interface for the channels stdlib module.
 * Bounded, blocking channels for message passing between threads,
 * built on POSIX pthreads.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_CHANNELS_H
#define GRAY_CHANNELS_H

#include "../runtime/runtime.h"
#include <stdint.h>
#include <stdbool.h>

/*@man Channel
 *@module channels
 *@group Types
 *@kind type
 *@field capacity i64
 *@field count i64
 *@field is_closed bool
 *@desc A bounded channel. capacity is the buffer size, count the values waiting and is_closed whether close() was called. Members are read-only.
 *@example
 *   import @channels
 *   mut ch Channel = channels.open(4)
 *   channels.send(ch, 1)
 *   println(ch.count)
 *@end
 */
typedef struct {
    void *_internal; /* GrayChannelInternal* */
} GrayChannel;

/*@man open
 *@module channels
 *@group Lifecycle
 *@sig open(capacity i64) -> Channel
 *@desc Create a buffered channel with the given capacity. A capacity below 1 is a runtime panic.
 *@example
 *   import @channels
 *   mut ch Channel = channels.open(10)
 *@end
 */
/* Create a buffered channel with given capacity. */
GrayChannel gray_channels_open(int64_t capacity);

/*@man send
 *@module channels
 *@group Send/Receive
 *@sig send(ch Channel, value i64)
 *@desc Send a value into a channel. Blocks if the channel is full. Sending on a closed channel is a runtime panic.
 *@example
 *   import @channels
 *   channels.send(ch, 42)
 *@end
 */
/* Send a value into the channel. Blocks if full. */
void gray_channels_send(GrayChannel handle, int64_t value);

/*@man receive
 *@module channels
 *@group Send/Receive
 *@sig receive(ch Channel) -> i64
 *@desc Receive a value from a channel. Blocks if the channel is empty.
 *@example
 *   import @channels
 *   mut val i64 = channels.receive(ch)
 *@end
 */
/* Receive a value from the channel. Blocks if empty. */
int64_t gray_channels_receive(GrayChannel handle);

/*@man close
 *@module channels
 *@group Lifecycle
 *@sig close(ch Channel)
 *@desc Close a channel.
 *@example
 *   import @channels
 *   channels.close(ch)
 *@end
 */
/* Close a channel. */
void gray_channels_close(GrayChannel handle);

/* Members of a Channel value, read by generated code. */
int64_t gray_member_Channel_capacity(GrayChannel handle);
int64_t gray_member_Channel_count(GrayChannel handle);
bool gray_member_Channel_is_closed(GrayChannel handle);

/*@man try_send
 *@module channels
 *@group Send/Receive
 *@sig try_send(ch Channel, value i64) -> bool
 *@desc Non-blocking send. Returns true if the value was sent, false if the channel is full.
 *@example
 *   import @channels
 *   if channels.try_send(ch, 42) {
 *       println("sent")
 *   }
 *@end
 */
bool gray_channels_try_send(GrayChannel handle, int64_t value);

/*@man try_receive
 *@module channels
 *@group Send/Receive
 *@sig try_receive(ch Channel) -> (i64, bool)
 *@desc Non-blocking receive. Returns the value and true if available, or (0, false) if empty. Always use destructuring.
 *@example
 *   import @channels
 *   mut val i64, ok bool = channels.try_receive(ch)
 *   if ok { println("got ${val}") }
 *@end
 */
typedef struct { int64_t v0; bool v1; } GrayChannelTryRecv;
GrayChannelTryRecv gray_channels_try_receive(GrayChannel handle);

/* The values currently buffered, taken under the lock; what len() emits. */
int64_t gray_channels_len(GrayChannel handle);

#endif
