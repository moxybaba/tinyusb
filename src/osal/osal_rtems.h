/*
 * SPDX-FileCopyrightText: Copyright (c) 2026 Moksh Panicker
 * SPDX-License-Identifier: MIT
 *
 * This file is part of the TinyUSB stack.
 */

#ifndef TUSB_OSAL_RTEMS_H_
#define TUSB_OSAL_RTEMS_H_

#include <rtems.h>
#include <rtems/thread.h>
#include <rtems/rtems/intr.h>
#include <rtems/rtems/message.h>
#include <rtems/rtems/tasks.h>
#include <rtems/rtems/clock.h>

#ifdef __cplusplus
extern "C" {
#endif

//--------------------------------------------------------------------+
// TASK API
//--------------------------------------------------------------------+
typedef rtems_id osal_task_handle_t;

TU_ATTR_ALWAYS_INLINE static inline osal_task_handle_t osal_task_get_current_handle(void) {
  return rtems_task_self();
}

TU_ATTR_ALWAYS_INLINE static inline void osal_task_delay(uint32_t msec) {
  rtems_interval ticks =
    (msec * rtems_clock_get_ticks_per_second() + 999u) / 1000u;
  if (ticks == 0) {
    ticks = 1;
  }
  rtems_task_wake_after(ticks);
}

TU_ATTR_ALWAYS_INLINE static inline uint32_t osal_time_millis(void) {
  return (uint32_t)(rtems_clock_get_uptime_nanoseconds() / 1000000ull);
}

//--------------------------------------------------------------------+
// Spinlock API
// rtems_interrupt_lock covers both SMP and non-SMP configurations.
//--------------------------------------------------------------------+
typedef struct {
  rtems_interrupt_lock         lock;
  rtems_interrupt_lock_context ctx;
} osal_spinlock_t;

#define OSAL_SPINLOCK_DEF(_name, _int_set)   osal_spinlock_t _name

TU_ATTR_ALWAYS_INLINE static inline void osal_spin_init(osal_spinlock_t *s) {
  (void) s;
  rtems_interrupt_lock_initialize(&s->lock, "tusb");
}

TU_ATTR_ALWAYS_INLINE static inline void osal_spin_deinit(osal_spinlock_t *s) {
  (void) s;
  rtems_interrupt_lock_destroy(&s->lock);
}

TU_ATTR_ALWAYS_INLINE static inline void osal_spin_lock(osal_spinlock_t *s, bool in_isr) {
  (void) in_isr;
  rtems_interrupt_lock_acquire(&s->lock, &s->ctx);
}

TU_ATTR_ALWAYS_INLINE static inline void osal_spin_unlock(osal_spinlock_t *s, bool in_isr) {
  (void) in_isr;
  rtems_interrupt_lock_release(&s->lock, &s->ctx);
}

//--------------------------------------------------------------------+
// Semaphore API
//--------------------------------------------------------------------+
typedef rtems_binary_semaphore osal_semaphore_def_t;
typedef rtems_binary_semaphore *osal_semaphore_t;

TU_ATTR_ALWAYS_INLINE static inline
osal_semaphore_t osal_semaphore_create(osal_semaphore_def_t *semdef) {
  rtems_binary_semaphore_init(semdef, "tusb");
  return semdef;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_semaphore_delete(osal_semaphore_t sem) {
  rtems_binary_semaphore_destroy(sem);
  return true;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_semaphore_post(osal_semaphore_t sem,
                                                              bool in_isr) {
  (void) in_isr;
  rtems_binary_semaphore_post(sem);
  return true;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_semaphore_wait(osal_semaphore_t sem,
                                                              uint32_t msec) {
  if (msec == OSAL_TIMEOUT_WAIT_FOREVER) {
    rtems_binary_semaphore_wait(sem);
    return true;
  }
  if (msec == OSAL_TIMEOUT_NOTIMEOUT) {
    return rtems_binary_semaphore_try_wait(sem) == 0;
  }
  uint32_t ticks =
    (msec * rtems_clock_get_ticks_per_second() + 999u) / 1000u;
  if (ticks == 0) {
    ticks = 1;
  }
  return rtems_binary_semaphore_wait_timed_ticks(sem, ticks) == 0;
}

TU_ATTR_ALWAYS_INLINE static inline void osal_semaphore_reset(osal_semaphore_t sem) {
  rtems_binary_semaphore_try_wait(sem);
}

//--------------------------------------------------------------------+
// MUTEX API (priority inheritance)
//--------------------------------------------------------------------+
typedef rtems_mutex osal_mutex_def_t;
typedef rtems_mutex *osal_mutex_t;

TU_ATTR_ALWAYS_INLINE static inline osal_mutex_t osal_mutex_create(osal_mutex_def_t *mdef) {
  rtems_mutex_init(mdef, "tusb");
  return mdef;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_mutex_delete(osal_mutex_t mutex) {
  rtems_mutex_destroy(mutex);
  return true;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_mutex_lock(osal_mutex_t mutex, uint32_t msec) {
  (void) msec;
  rtems_mutex_lock(mutex);
  return true;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_mutex_unlock(osal_mutex_t mutex) {
  rtems_mutex_unlock(mutex);
  return true;
}

//--------------------------------------------------------------------+
// QUEUE API
//--------------------------------------------------------------------+

#define OSAL_QUEUE_DEF(_int_set, _name, _depth, _type)                    \
  static RTEMS_MESSAGE_QUEUE_BUFFER(sizeof(_type)) _name##_buf[(_depth)]; \
  osal_queue_def_t _name = {                                               \
    .item_sz = sizeof(_type),                                              \
    .cfg = {                                                               \
      .name                      = rtems_build_name('T','U','S','B'),     \
      .maximum_pending_messages   = (_depth),                              \
      .maximum_message_size       = sizeof(_type),                         \
      .storage_size               = sizeof(_name##_buf),                   \
      .storage_area               = _name##_buf,                           \
      .storage_free               = NULL,                                  \
    }                                                                      \
  }

typedef struct {
  rtems_id                   id;
  size_t                     item_sz;
  rtems_message_queue_config cfg;
} osal_queue_def_t;

typedef osal_queue_def_t *osal_queue_t;

TU_ATTR_ALWAYS_INLINE static inline osal_queue_t osal_queue_create(osal_queue_def_t *qdef) {
  if (rtems_message_queue_construct(&qdef->cfg, &qdef->id) != RTEMS_SUCCESSFUL) {
    return NULL;
  }
  return qdef;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_queue_delete(osal_queue_t q) {
  return rtems_message_queue_delete(q->id) == RTEMS_SUCCESSFUL;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_queue_receive(osal_queue_t q, void *data,
                                                             uint32_t msec) {
  size_t         sz;
  rtems_option   opt;
  rtems_interval ticks;

  if (msec == OSAL_TIMEOUT_WAIT_FOREVER) {
    opt   = RTEMS_WAIT;
    ticks = RTEMS_NO_TIMEOUT;
  } else if (msec == OSAL_TIMEOUT_NOTIMEOUT) {
    opt   = RTEMS_NO_WAIT;
    ticks = 0;
  } else {
    opt   = RTEMS_WAIT;
    ticks = (msec * rtems_clock_get_ticks_per_second() + 999u) / 1000u;
    if (ticks == 0) {
      ticks = 1;
    }
  }
  return rtems_message_queue_receive(q->id, data, &sz, opt, ticks)
         == RTEMS_SUCCESSFUL;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_queue_send(osal_queue_t q,
                                                          void const *data,
                                                          bool in_isr) {
  (void) in_isr;
  return rtems_message_queue_send(q->id, data, q->item_sz) == RTEMS_SUCCESSFUL;
}

TU_ATTR_ALWAYS_INLINE static inline bool osal_queue_empty(osal_queue_t q) {
  uint32_t pending;
  return rtems_message_queue_get_number_pending(q->id, &pending) == RTEMS_SUCCESSFUL
         && pending == 0;
}

#ifdef __cplusplus
}
#endif

#endif /* TUSB_OSAL_RTEMS_H_ */

// Invalid queue handle
