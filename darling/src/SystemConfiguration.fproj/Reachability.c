#include <SystemConfiguration/SystemConfiguration.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdint.h>

/* Match Darling's Network provider policy: a stable, synthetic online path.
 * Scheduling still owns and delivers callbacks using the requested executor. */
struct Callback {
    unsigned references;
    SCNetworkReachabilityCallBack function;
    SCNetworkReachabilityContext context;
};

struct __SCNetworkReachability {
    CFRuntimeBase base;
    pthread_mutex_t lock;
    Boolean lockInitialized;
    struct Callback *callback;
    dispatch_queue_t queue;
    CFRunLoopSourceRef source;
    CFMutableArrayRef schedules;
    uint64_t generation;
};

typedef struct __SCNetworkReachability *Reachability;

static void releaseCallback(struct Callback *callback) {
    if (callback && __sync_sub_and_fetch(&callback->references, 1) == 0) {
        if (callback->context.release)
            callback->context.release(callback->context.info);
        free(callback);
    }
}

static void finalize(CFTypeRef value) {
    Reachability target = (Reachability)value;
    releaseCallback(target->callback);
    if (target->queue)
        dispatch_release(target->queue);
    if (target->schedules)
        CFRelease(target->schedules);
    if (target->lockInitialized)
        pthread_mutex_destroy(&target->lock);
}

static CFTypeID typeID;
static dispatch_once_t typeOnce;

static void registerType(void *unused) {
    static const CFRuntimeClass type = {
        .className = "SCNetworkReachability", .finalize = finalize
    };
    typeID = _CFRuntimeRegisterClass(&type);
}

CFTypeID SCNetworkReachabilityGetTypeID(void) {
    dispatch_once_f(&typeOnce, NULL, registerType);
    return typeID;
}

static Boolean valid(SCNetworkReachabilityRef target) {
    return target && CFGetTypeID(target) == SCNetworkReachabilityGetTypeID();
}

static SCNetworkReachabilityRef create(CFAllocatorRef allocator) {
    Reachability target = (Reachability)_CFRuntimeCreateInstance(allocator,
            SCNetworkReachabilityGetTypeID(), sizeof(*target) - sizeof(CFRuntimeBase), NULL);
    if (!target)
        return NULL;

    if (pthread_mutex_init(&target->lock, NULL) != 0) {
        CFRelease(target);
        return NULL;
    }
    target->lockInitialized = true;
    target->schedules = CFArrayCreateMutable(allocator, 0, &kCFTypeArrayCallBacks);
    if (!target->schedules) {
        CFRelease(target);
        return NULL;
    }
    return target;
}

SCNetworkReachabilityRef SCNetworkReachabilityCreateWithName(CFAllocatorRef allocator, const char *name) {
    return name && *name ? create(allocator) : NULL;
}

static Boolean validAddress(const struct sockaddr *address) {
    return address && (address->sa_family == AF_INET || address->sa_family == AF_INET6);
}

SCNetworkReachabilityRef SCNetworkReachabilityCreateWithAddress(CFAllocatorRef allocator,
        const struct sockaddr *address) {
    return validAddress(address) ? create(allocator) : NULL;
}

SCNetworkReachabilityRef SCNetworkReachabilityCreateWithAddressPair(CFAllocatorRef allocator,
        const struct sockaddr *local, const struct sockaddr *remote) {
    if ((!local && !remote) || (local && !validAddress(local)) || (remote && !validAddress(remote)))
        return NULL;
    return create(allocator);
}

Boolean SCNetworkReachabilityGetFlags(SCNetworkReachabilityRef target, SCNetworkReachabilityFlags *flags) {
    if (!valid(target) || !flags)
        return false;
    *flags = kSCNetworkReachabilityFlagsReachable;
    return true;
}

Boolean SCNetworkReachabilitySetCallback(SCNetworkReachabilityRef value,
        SCNetworkReachabilityCallBack function, SCNetworkReachabilityContext *context) {
    if (!valid(value) || (context && context->version != 0))
        return false;

    struct Callback *callback = NULL;
    if (function || context) {
        callback = calloc(1, sizeof(*callback));
        if (!callback)
            return false;
        callback->references = 1;
        callback->function = function;
        if (context)
            callback->context = *context;
        if (callback->context.retain)
            callback->context.info = (void *)callback->context.retain(callback->context.info);
    }

    Reachability target = (Reachability)value;
    pthread_mutex_lock(&target->lock);
    struct Callback *previous = target->callback;
    target->callback = callback;
    pthread_mutex_unlock(&target->lock);
    releaseCallback(previous);
    return true;
}

static void deliver(Reachability target, uint64_t generation, Boolean onQueue) {
    pthread_mutex_lock(&target->lock);
    Boolean scheduled = onQueue ? target->queue != NULL : target->source != NULL;
    struct Callback *callback = scheduled && generation == target->generation ? target->callback : NULL;
    if (callback && !callback->function)
        callback = NULL;
    if (callback)
        __sync_add_and_fetch(&callback->references, 1);
    pthread_mutex_unlock(&target->lock);

    if (callback) {
        callback->function(target, kSCNetworkReachabilityFlagsReachable, callback->context.info);
        releaseCallback(callback);
    }
}

struct Delivery {
    Reachability target;
    uint64_t generation;
};

static void deliverQueue(void *info) {
    struct Delivery *delivery = info;
    deliver(delivery->target, delivery->generation, true);
    CFRelease(delivery->target);
    free(delivery);
}

Boolean SCNetworkReachabilitySetDispatchQueue(SCNetworkReachabilityRef value, dispatch_queue_t queue) {
    if (!valid(value))
        return false;

    struct Delivery *delivery = queue ? malloc(sizeof(*delivery)) : NULL;
    if (queue && !delivery)
        return false;
    Reachability target = (Reachability)value;
    pthread_mutex_lock(&target->lock);
    if (target->source || (queue && target->queue) || (!queue && !target->queue)) {
        pthread_mutex_unlock(&target->lock);
        free(delivery);
        return false;
    }

    dispatch_queue_t previous = target->queue;
    target->queue = queue;
    target->generation++;
    if (queue) {
        dispatch_retain(queue);
        dispatch_retain(queue); /* Keep the executor alive through enqueue. */
        delivery->target = (Reachability)CFRetain(target);
        delivery->generation = target->generation;
    }
    pthread_mutex_unlock(&target->lock);

    if (previous)
        dispatch_release(previous);
    if (queue) {
        dispatch_async_f(queue, delivery, deliverQueue);
        dispatch_release(queue);
    }
    return true;
}

static void deliverSource(void *info) {
    CFArrayRef context = info;
    Reachability target = (Reachability)CFArrayGetValueAtIndex(context, 0);
    int64_t generation;
    CFNumberGetValue(CFArrayGetValueAtIndex(context, 1), kCFNumberSInt64Type, &generation);
    deliver(target, generation, false);
}

static CFIndex findSchedule(Reachability target, CFRunLoopRef loop, CFStringRef mode) {
    for (CFIndex i = 0; i < CFArrayGetCount(target->schedules); ++i) {
        CFArrayRef pair = CFArrayGetValueAtIndex(target->schedules, i);
        if (CFArrayGetValueAtIndex(pair, 0) == loop && CFEqual(CFArrayGetValueAtIndex(pair, 1), mode))
            return i;
    }
    return kCFNotFound;
}

Boolean SCNetworkReachabilityScheduleWithRunLoop(SCNetworkReachabilityRef value,
        CFRunLoopRef loop, CFStringRef mode) {
    if (!valid(value) || !loop || !mode)
        return false;
    Reachability target = (Reachability)value;
    pthread_mutex_lock(&target->lock);
    if (target->queue) {
        pthread_mutex_unlock(&target->lock);
        return false;
    }
    Boolean first = target->source == NULL;
    const void *pairValues[] = {loop, mode};
    CFArrayRef pair = CFArrayCreate(NULL, pairValues, 2, &kCFTypeArrayCallBacks);
    if (!pair) {
        pthread_mutex_unlock(&target->lock);
        return false;
    }
    if (!target->source) {
        int64_t generation = ++target->generation;
        CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt64Type, &generation);
        const void *contextValues[] = {target, number};
        CFArrayRef info = number ? CFArrayCreate(NULL, contextValues, 2, &kCFTypeArrayCallBacks) : NULL;
        if (info) {
            CFRunLoopSourceContext context = {
                .info = (void *)info, .retain = CFRetain, .release = CFRelease, .perform = deliverSource
            };
            target->source = CFRunLoopSourceCreate(NULL, 0, &context);
            CFRelease(info);
        }
        if (number)
            CFRelease(number);
        if (!target->source) {
            CFRelease(pair);
            pthread_mutex_unlock(&target->lock);
            return false;
        }
    }
    CFArrayAppendValue(target->schedules, pair);
    CFRelease(pair);
    CFRunLoopAddSource(loop, target->source, mode);
    if (first)
        CFRunLoopSourceSignal(target->source);
    pthread_mutex_unlock(&target->lock);
    CFRunLoopWakeUp(loop);
    return true;
}

Boolean SCNetworkReachabilityUnscheduleFromRunLoop(SCNetworkReachabilityRef value,
        CFRunLoopRef loop, CFStringRef mode) {
    if (!valid(value) || !loop || !mode)
        return false;
    Reachability target = (Reachability)CFRetain(value);
    CFRunLoopSourceRef removed = NULL;
    pthread_mutex_lock(&target->lock);
    CFIndex index = findSchedule(target, loop, mode);
    if (index != kCFNotFound) {
        CFArrayRemoveValueAtIndex(target->schedules, index);
        if (findSchedule(target, loop, mode) == kCFNotFound)
            CFRunLoopRemoveSource(loop, target->source, mode);
        if (CFArrayGetCount(target->schedules) == 0) {
            removed = target->source;
            target->source = NULL;
            target->generation++;
        }
    }
    pthread_mutex_unlock(&target->lock);
    if (removed) {
        CFRunLoopSourceInvalidate(removed);
        CFRelease(removed);
    }
    CFRelease(target);
    return index != kCFNotFound;
}
