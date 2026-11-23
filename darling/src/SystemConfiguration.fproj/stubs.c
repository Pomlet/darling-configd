#include <SystemConfiguration/SystemConfiguration.h>
#include <SystemConfiguration/SCNetworkConfiguration.h>
#include <SystemConfiguration/SCNetworkConnection.h>
#include <CoreFoundation/CFRuntime.h>
#include <dispatch/dispatch.h>
#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <mach/mach_error.h>
#include <servers/bootstrap.h>
#include "SCErrorMessages.h"

#ifdef DEBUG
#define STUB() printf("STUB %s\n", __func__)
#else
#define STUB() do {} while (0)
#endif

const CFStringRef kSCDynamicStoreUseSessionKeys = CFSTR("UseSessionKeys");

const CFStringRef kSCNetworkInterfaceType6to4      = CFSTR("6to4");
const CFStringRef kSCNetworkInterfaceTypeBluetooth  = CFSTR("Bluetooth");
const CFStringRef kSCNetworkInterfaceTypeBond       = CFSTR("Bond");
const CFStringRef kSCNetworkInterfaceTypeBridge     = CFSTR("Bridge");
const CFStringRef kSCNetworkInterfaceTypeEthernet   = CFSTR("Ethernet");
const CFStringRef kSCNetworkInterfaceTypeFireWire   = CFSTR("FireWire");
const CFStringRef kSCNetworkInterfaceTypeIEEE80211  = CFSTR("IEEE80211");
const CFStringRef kSCNetworkInterfaceTypeIPSec      = CFSTR("IPSec");
const CFStringRef kSCNetworkInterfaceTypeIrDA       = CFSTR("IrDA");
const CFStringRef kSCNetworkInterfaceTypeL2TP       = CFSTR("L2TP");
const CFStringRef kSCNetworkInterfaceTypeLoopback   = CFSTR("Loopback");
const CFStringRef kSCNetworkInterfaceTypeModem      = CFSTR("Modem");
const CFStringRef kSCNetworkInterfaceTypePPP        = CFSTR("PPP");
const CFStringRef kSCNetworkInterfaceTypePPTP       = CFSTR("PPTP");
const CFStringRef kSCNetworkInterfaceTypeSerial     = CFSTR("Serial");
const CFStringRef kSCNetworkInterfaceTypeVLAN       = CFSTR("VLAN");
const CFStringRef kSCNetworkInterfaceTypeVPN        = CFSTR("VPN");
const CFStringRef kSCNetworkInterfaceTypeWWAN       = CFSTR("WWAN");
const CFStringRef kSCNetworkInterfaceTypeIPv4       = CFSTR("IPv4");

CFStringRef SCNetworkInterfaceGetInterfaceType(SCNetworkInterfaceRef interface)
{
    STUB();
    return NULL;
}

SCNetworkServiceRef SCNetworkServiceCopy(SCPreferencesRef prefs, CFStringRef serviceID)
{
    STUB();
    return NULL;
}

SCNetworkInterfaceRef SCNetworkServiceGetInterface(SCNetworkServiceRef service)
{
    STUB();
    return NULL;
}

SCPreferencesRef SCPreferencesCreate(CFAllocatorRef allocator, CFStringRef name,
                                     CFStringRef prefsID)
{
    STUB();
    return NULL;
}

CFDictionaryRef SCPreferencesPathGetValue(SCPreferencesRef prefs, CFStringRef path)
{
    STUB();
    return NULL;
}

CFTypeID SCNetworkConnectionGetTypeID(void)
{
    STUB();
	return 0;
}

Boolean SCNetworkConnectionScheduleWithRunLoop(SCNetworkConnectionRef ref, CFRunLoopRef rl, CFStringRef rlMode)
{
    STUB();
	return 0;
}

Boolean SCNetworkConnectionUnscheduleFromRunLoop(SCNetworkConnectionRef ref, CFRunLoopRef rl, CFStringRef rlMode)
{
    STUB();
	return 0;
}

Boolean SCNetworkConnectionStop(SCNetworkConnectionRef ref, Boolean force)
{
    STUB();
	return 0;
}

Boolean SCNetworkConnectionStart(SCNetworkConnectionRef ref, CFDictionaryRef userOptions, Boolean linger)
{
    STUB();
	return 0;
}

Boolean
SCNetworkConnectionCopyUserPreferences		(
						CFDictionaryRef				  __nullable	selectionOptions,
						CFStringRef		__nonnull	* __nullable	serviceID,
						CFDictionaryRef		__nonnull	* __nullable	userOptions
						)			__OSX_AVAILABLE_STARTING(__MAC_10_3,__IPHONE_NA) {
    STUB();
	return 0;
}

SCNetworkConnectionRef SCNetworkConnectionCreateWithServiceID(CFAllocatorRef allocator, CFStringRef serviceID, SCNetworkConnectionCallBack cb, SCNetworkConnectionContext* ctxt)
{
    STUB();
	return NULL;
}

static socklen_t sockaddrLength(int family)
{
	switch (family) {
		case AF_INET:
			return sizeof(struct sockaddr_in);
		case AF_INET6:
			return sizeof(struct sockaddr_in6);
		default:
			return 0;
	}
}

static Boolean sameAddress(const struct sockaddr* a, const struct sockaddr* b)
{
	if (a->sa_family != b->sa_family)
		return FALSE;
	if (a->sa_family == AF_INET)
		return ((const struct sockaddr_in*) a)->sin_addr.s_addr
			== ((const struct sockaddr_in*) b)->sin_addr.s_addr;
	return memcmp(&((const struct sockaddr_in6*) a)->sin6_addr,
		&((const struct sockaddr_in6*) b)->sin6_addr, sizeof(struct in6_addr)) == 0;
}

static void documentationAddress(int family, struct sockaddr_storage* address)
{
	memset(address, 0, sizeof(*address));
	if (family == AF_INET) {
		struct sockaddr_in* sin = (struct sockaddr_in*) address;
		sin->sin_len = sizeof(*sin);
		sin->sin_family = AF_INET;
		inet_pton(AF_INET, "192.0.2.1", &sin->sin_addr);
	} else {
		struct sockaddr_in6* sin6 = (struct sockaddr_in6*) address;
		sin6->sin6_len = sizeof(*sin6);
		sin6->sin6_family = AF_INET6;
		inet_pton(AF_INET6, "2001:db8::1", &sin6->sin6_addr);
	}
}

CFStringRef SCDynamicStoreKeyCreateProxies(CFAllocatorRef allocator)
{
	return SCDynamicStoreKeyCreateNetworkGlobalEntity(allocator,
							  kSCDynamicStoreDomainState,
							  kSCEntNetProxies);
}

const char *SCErrorString(int status)
{
	size_t i;

	for (i = 0; i < nSC_ERRMSGS; i++) {
		if (sc_errmsgs[i].status == status) {
			return sc_errmsgs[i].message;
		}
	}
	if ((status > 0) && (status <= ELAST)) {
		return strerror(status);
	}
	if ((status >= BOOTSTRAP_SUCCESS) && (status <= BOOTSTRAP_NO_MEMORY)) {
		return bootstrap_strerror(status);
	}
	return mach_error_string(status);
}

/*
 * SCDynamicStore
 *
 * There is no configd store in Darling. A store session is a real object
 * that accepts notification keys and can be scheduled, but no change
 * notifications are delivered: the callout is never called and the run
 * loop source never fires. SCDynamicStoreCopyValue answers the global IPv4
 * and IPv6 state keys with the interface the kernel routes Internet
 * traffic through, and finds no value for any other key.
 */
struct __SCDynamicStore {
	CFRuntimeBase base;
	CFStringRef name;
	CFArrayRef notificationKeys;
	CFArrayRef notificationPatterns;
	SCDynamicStoreCallBack callout;
	SCDynamicStoreContext context;
};

static void storeFinalize(CFTypeRef cf)
{
	struct __SCDynamicStore* store = (struct __SCDynamicStore*) cf;

	if (store->name != NULL)
		CFRelease(store->name);
	if (store->notificationKeys != NULL)
		CFRelease(store->notificationKeys);
	if (store->notificationPatterns != NULL)
		CFRelease(store->notificationPatterns);
	if (store->context.release != NULL && store->context.info != NULL)
		store->context.release(store->context.info);
}

static CFStringRef storeCopyDescription(CFTypeRef cf)
{
	struct __SCDynamicStore* store = (struct __SCDynamicStore*) cf;

	return CFStringCreateWithFormat(NULL, NULL,
		CFSTR("<SCDynamicStore %p> {name = %@}"), cf,
		(store->name != NULL) ? store->name : CFSTR(""));
}

static const CFRuntimeClass storeClass = {
	.version = 0,
	.className = "SCDynamicStore",
	.finalize = storeFinalize,
	.copyDebugDesc = storeCopyDescription,
};

static CFTypeID storeTypeID = _kCFRuntimeNotATypeID;

static void storeRegisterClass(void* unused)
{
	storeTypeID = _CFRuntimeRegisterClass(&storeClass);
}

CFTypeID SCDynamicStoreGetTypeID(void)
{
	static dispatch_once_t once;

	dispatch_once_f(&once, NULL, storeRegisterClass);
	return storeTypeID;
}

static Boolean isStore(SCDynamicStoreRef store)
{
	return store != NULL && CFGetTypeID(store) == SCDynamicStoreGetTypeID();
}

SCDynamicStoreRef SCDynamicStoreCreate(CFAllocatorRef allocator, CFStringRef name, SCDynamicStoreCallBack callout, SCDynamicStoreContext *context)
{
	struct __SCDynamicStore* store;

	store = (struct __SCDynamicStore*) _CFRuntimeCreateInstance(allocator,
		SCDynamicStoreGetTypeID(),
		sizeof(struct __SCDynamicStore) - sizeof(CFRuntimeBase), NULL);
	if (store == NULL)
		return NULL;

	if (name != NULL)
		store->name = CFStringCreateCopy(allocator, name);
	store->callout = callout;
	if (callout != NULL && context != NULL) {
		store->context = *context;
		if (store->context.retain != NULL && store->context.info != NULL)
			store->context.info = (void*) store->context.retain(store->context.info);
	}
	return (SCDynamicStoreRef) store;
}

SCDynamicStoreRef __nullable SCDynamicStoreCreateWithOptions(CFAllocatorRef __nullable allocator, CFStringRef name, CFDictionaryRef __nullable storeOptions, SCDynamicStoreCallBack __nullable callout, SCDynamicStoreContext* __nullable context)
{
	return SCDynamicStoreCreate(allocator, name, callout, context);
};

Boolean SCDynamicStoreSetDispatchQueue(SCDynamicStoreRef store, dispatch_queue_t queue)
{
	return isStore(store);
}

Boolean SCDynamicStoreSetNotificationKeys(SCDynamicStoreRef store, CFArrayRef __nullable keys, CFArrayRef __nullable patterns) {
	struct __SCDynamicStore* s = (struct __SCDynamicStore*) store;

	if (!isStore(store))
		return FALSE;

	if (keys != NULL)
		CFRetain(keys);
	if (patterns != NULL)
		CFRetain(patterns);
	if (s->notificationKeys != NULL)
		CFRelease(s->notificationKeys);
	if (s->notificationPatterns != NULL)
		CFRelease(s->notificationPatterns);
	s->notificationKeys = keys;
	s->notificationPatterns = patterns;
	return TRUE;
}

static void storeSourcePerform(void* info)
{
}

CFRunLoopSourceRef SCDynamicStoreCreateRunLoopSource(CFAllocatorRef allocator, SCDynamicStoreRef store, CFIndex order)
{
	CFRunLoopSourceContext context;

	if (!isStore(store))
		return NULL;

	// The source keeps the session alive while it exists.
	memset(&context, 0, sizeof(context));
	context.info = (void*) store;
	context.retain = CFRetain;
	context.release = CFRelease;
	context.copyDescription = CFCopyDescription;
	context.perform = storeSourcePerform;
	return CFRunLoopSourceCreate(allocator, order, &context);
}

// The interface whose address the kernel picks for a connection towards a
// documentation address (see documentationAddress()), i.e. the interface of
// the default route. Nothing is sent.
static CFStringRef copyPrimaryInterface(int family)
{
	struct sockaddr_storage remote, local;
	socklen_t localLen = sizeof(local);
	struct ifaddrs *interfaces, *ifa;
	CFStringRef name = NULL;
	int fd, err;

	documentationAddress(family, &remote);
	fd = socket(family, SOCK_DGRAM, 0);
	if (fd < 0)
		return NULL;
	err = connect(fd, (struct sockaddr*) &remote, sockaddrLength(family));
	if (err == 0)
		err = getsockname(fd, (struct sockaddr*) &local, &localLen);
	close(fd);
	if (err != 0)
		return NULL;

	if (getifaddrs(&interfaces) != 0)
		return NULL;
	for (ifa = interfaces; ifa != NULL; ifa = ifa->ifa_next) {
		if (ifa->ifa_addr == NULL || !(ifa->ifa_flags & IFF_UP)
			|| (ifa->ifa_flags & IFF_LOOPBACK)
			|| ifa->ifa_addr->sa_family != family)
			continue;
		if (sameAddress(ifa->ifa_addr, (struct sockaddr*) &local)) {
			name = CFStringCreateWithCString(NULL, ifa->ifa_name, kCFStringEncodingUTF8);
			break;
		}
	}
	freeifaddrs(interfaces);
	return name;
}

static Boolean isGlobalStateKey(CFStringRef key, CFStringRef entity)
{
	CFStringRef globalKey;
	Boolean equal;

	globalKey = SCDynamicStoreKeyCreateNetworkGlobalEntity(NULL,
		kSCDynamicStoreDomainState, entity);
	if (globalKey == NULL)
		return FALSE;
	equal = CFEqual(key, globalKey);
	CFRelease(globalKey);
	return equal;
}

CFPropertyListRef SCDynamicStoreCopyValue(SCDynamicStoreRef store, CFStringRef key)
{
	CFStringRef primary;
	CFDictionaryRef value;
	int family;

	if (key == NULL || CFGetTypeID(key) != CFStringGetTypeID())
		return NULL;
	if (store != NULL && !isStore(store))
		return NULL;

	if (isGlobalStateKey(key, kSCEntNetIPv4))
		family = AF_INET;
	else if (isGlobalStateKey(key, kSCEntNetIPv6))
		family = AF_INET6;
	else
		return NULL;

	primary = copyPrimaryInterface(family);
	if (primary == NULL)
		return NULL;

	const void* keys[] = { kSCDynamicStorePropNetPrimaryInterface };
	const void* values[] = { primary };
	value = CFDictionaryCreate(NULL, keys, values, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(primary);
	return value;
}

CFStringRef SCDynamicStoreKeyCreateComputerName(CFAllocatorRef allocator) {
	return SCDynamicStoreKeyCreate(allocator, CFSTR("%@/%@"),
				       kSCDynamicStoreDomainSetup, kSCCompSystem);
};

Boolean SCPreferencesSetComputerName(SCPreferencesRef	prefs, CFStringRef __nullable	name, CFStringEncoding	nameEncoding) {
	STUB();
	return FALSE;
};

Boolean SCPreferencesSetLocalHostName(SCPreferencesRef	prefs, CFStringRef __nullable	name) {
	STUB();
	return FALSE;
};

CFStringRef SCDynamicStoreKeyCreateHostNames(CFAllocatorRef allocator) {
	return SCDynamicStoreKeyCreate(allocator, CFSTR("%@/%@/%@"),
				       kSCDynamicStoreDomainSetup, kSCCompNetwork,
				       kSCCompHostNames);
};

CFArrayRef SCNetworkInterfaceCopyAll(void)
{
	STUB();
	return CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
}

SCNetworkConnectionRef SCNetworkConnectionCreateWithService(CFAllocatorRef allocator, SCNetworkServiceRef service, SCNetworkConnectionCallBack callout, SCNetworkConnectionContext* context)
{
	STUB();
	return NULL;
}

CFArrayRef SCNetworkConnectionCopyAvailableServices(SCNetworkSetRef set)
{
	STUB();
	return CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
}

CFDictionaryRef SCNetworkConnectionCopyExtendedStatus(SCNetworkConnectionRef connection)
{
	STUB();
	return CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

CFDictionaryRef SCNetworkConnectionCopyStatistics(SCNetworkConnectionRef connection)
{
	STUB();
	return CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

SCNetworkServiceRef SCNetworkConnectionGetService(SCNetworkConnectionRef connection)
{
	STUB();
	return NULL;
}

SCNetworkConnectionStatus SCNetworkConnectionGetStatus(SCNetworkConnectionRef connection)
{
	STUB();
	return kSCNetworkConnectionInvalid;
}
