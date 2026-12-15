export type AuthMethod = 'login' | 'register'

export interface AuthReply {
  success: boolean
  message: string
}

interface NativeRequest {
  id: string
  method: AuthMethod
  email: string
  password: string
}

interface NativeMessageHandler {
  postMessage(message: NativeRequest): void
}

interface AndroidBridge {
  postMessage(message: string): void
}

interface CefQueryOptions {
  request: string
  onSuccess: (response: string) => void
  onFailure: (code: number, message: string) => void
}

declare global {
  interface Window {
    webkit?: {
      messageHandlers?: {
        deunic?: NativeMessageHandler
      }
    }
    DeUnic?: AndroidBridge
    cefQuery?: (options: CefQueryOptions) => void
    __deunicResolve?: (id: string, reply: AuthReply) => void
  }
}

const pendingRequests = new Map<
  string,
  {
    resolve: (reply: AuthReply) => void
    reject: (error: Error) => void
    timeout: number
  }
>()

let nextRequestId = 0

function isAuthReply(value: unknown): value is AuthReply {
  return (
    typeof value === 'object' &&
    value !== null &&
    'success' in value &&
    typeof value.success === 'boolean' &&
    'message' in value &&
    typeof value.message === 'string'
  )
}

function resolveNativeReply(id: string, reply: unknown) {
  const pending = pendingRequests.get(id)
  if (!pending) {
    return
  }

  window.clearTimeout(pending.timeout)
  pendingRequests.delete(id)
  if (isAuthReply(reply)) {
    pending.resolve(reply)
  } else {
    pending.reject(new Error('Native සේවාවෙන් වලංගු නොවන පිළිතුරක් ලැබුණා.'))
  }
}

// Native WebView එක පිළිතුරු දුන් විට පොරොත්තුවෙන් ඇති Promise එක මෙයින් අවසන් කරයි.
window.__deunicResolve = (id, reply) => {
  resolveNativeReply(id, reply)
}

export function isNativeBridgeAvailable(): boolean {
  return Boolean(
    window.cefQuery ||
      window.DeUnic?.postMessage ||
      window.webkit?.messageHandlers?.deunic,
  )
}

export function requestAuthentication(
  method: AuthMethod,
  email: string,
  password: string,
): Promise<AuthReply> {
  const webkitHandler = window.webkit?.messageHandlers?.deunic
  const androidHandler = window.DeUnic
  const cefQuery = window.cefQuery
  if (!webkitHandler && !androidHandler && !cefQuery) {
    return Promise.reject(
      new Error(
        'C++ සේවාවට සම්බන්ධ නැහැ. DeUnic ඩෙස්ක්ටොප් යෙදුමෙන් විවෘත කරන්න.',
      ),
    )
  }

  const id = `${Date.now()}-${++nextRequestId}`
  return new Promise<AuthReply>((resolve, reject) => {
    const timeout = window.setTimeout(() => {
      pendingRequests.delete(id)
      reject(new Error('සේවාවෙන් පිළිතුරක් ලැබුණේ නැහැ. නැවත උත්සාහ කරන්න.'))
    }, 15_000)

    pendingRequests.set(id, { resolve, reject, timeout })
    try {
      const request = { id, method, email, password }
      if (cefQuery) {
        cefQuery({
          request: JSON.stringify(request),
          onSuccess: (response) => {
            let reply: unknown
            try {
              reply = JSON.parse(response)
            } catch {
              resolveNativeReply(id, null)
              return
            }
            resolveNativeReply(id, reply)
          },
          onFailure: (_code, message) => {
            const pending = pendingRequests.get(id)
            if (pending) {
              window.clearTimeout(pending.timeout)
              pendingRequests.delete(id)
              pending.reject(new Error(message || 'Native සේවාවට සම්බන්ධ විය නොහැක.'))
            }
          },
        })
      } else if (androidHandler) {
        androidHandler.postMessage(JSON.stringify(request))
      } else {
        webkitHandler?.postMessage(request)
      }
    } catch (error) {
      window.clearTimeout(timeout)
      pendingRequests.delete(id)
      reject(
        error instanceof Error
          ? error
          : new Error('Native සේවාවට ඉල්ලීම යැවිය නොහැක.'),
      )
    }
  })
}
