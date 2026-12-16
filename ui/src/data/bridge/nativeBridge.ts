import type {
  AuthMethod,
  AuthReply,
  SharingDeviceInfo,
  SharingStartInfo,
  PickedItem,
  TransferProgressInfo,
  IncomingOfferInfo,
  PairingRequestInfo,
  NativeEvent,
  GalleryCategory,
  GalleryFileInfo,
  GallerySaveResult,
  GalleryDeleteResult,
  SetReceiveDirResult,
} from '@/domain/types'

export type {
  AuthMethod,
  AuthReply,
  SharingDeviceInfo,
  SharingStartInfo,
  PickedItem,
  TransferProgressInfo,
  IncomingOfferInfo,
  PairingRequestInfo,
  NativeEvent,
  GalleryCategory,
  GalleryFileInfo,
  GallerySaveResult,
  GalleryDeleteResult,
  SetReceiveDirResult,
}

type NativeEventListener = (event: NativeEvent) => void

const nativeEventListeners = new Set<NativeEventListener>()

export function subscribeNativeEvents(listener: NativeEventListener): () => void {
  nativeEventListeners.add(listener)
  return () => {
    nativeEventListeners.delete(listener)
  }
}

interface NativeRequest {
  id: string
  method: string
  [key: string]: unknown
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
    __deunicResolve?: (id: string, reply: unknown) => void
    __deunicNativeEvent?: (event: unknown) => void
  }
}

const pendingRequests = new Map<
  string,
  {
    resolve: (reply: unknown) => void
    reject: (error: Error) => void
    timeout: number
  }
>()

let nextRequestId = 0

function resolveNativeReply(id: string, reply: unknown) {
  const pending = pendingRequests.get(id)
  if (!pending) return
  window.clearTimeout(pending.timeout)
  pendingRequests.delete(id)
  if (reply === null) {
    pending.reject(new Error('Invalid reply from the native service.'))
  } else {
    pending.resolve(reply)
  }
}

window.__deunicResolve = (id: string, reply: unknown) => {
  resolveNativeReply(id, reply)
}

window.__deunicNativeEvent = (event: unknown) => {
  if (!event || typeof event !== 'object' || !('kind' in event)) return
  const snapshot = Array.from(nativeEventListeners)
  for (const listener of snapshot) {
    try {
      listener(event as NativeEvent)
    } catch {
      // A broken listener must not break native event delivery.
    }
  }
}

export function isNativeBridgeAvailable(): boolean {
  return Boolean(
    window.cefQuery ||
      window.DeUnic?.postMessage ||
      window.webkit?.messageHandlers?.deunic,
  )
}

function getNativeHandlers() {
  return {
    webkitHandler: window.webkit?.messageHandlers?.deunic,
    androidHandler: window.DeUnic,
    cefQuery: window.cefQuery,
  }
}

export async function requestAuthentication(
  method: AuthMethod,
  email: string,
  password: string,
): Promise<AuthReply> {
  const { webkitHandler, androidHandler, cefQuery } = getNativeHandlers()
  if (!webkitHandler && !androidHandler && !cefQuery) {
    return Promise.reject(new Error('Cannot connect to the native service. Open DeUnic from the desktop app.'))
  }

  const id = `${Date.now()}-${++nextRequestId}`
  return new Promise<AuthReply>((resolve, reject) => {
    const timeout = window.setTimeout(() => {
      pendingRequests.delete(id)
      reject(new Error('No response from the service. Please try again.'))
    }, 30_000)
    pendingRequests.set(id, {
      resolve: (reply) => {
        if (
          typeof reply === 'object' &&
          reply !== null &&
          'success' in reply &&
          typeof (reply as { success?: unknown }).success === 'boolean' &&
          'message' in reply &&
          typeof (reply as { message?: unknown }).message === 'string'
        ) {
          resolve(reply as AuthReply)
        } else {
          reject(new Error('Invalid reply from the native service.'))
        }
      },
      reject,
      timeout,
    })

    try {
      const request = { id, method, email, password }
      if (cefQuery) {
        cefQuery({
          request: JSON.stringify(request),
          onSuccess: (response) => {
            try {
              resolveNativeReply(id, JSON.parse(response))
            } catch {
              resolveNativeReply(id, null)
            }
          },
          onFailure: (_code, message) => {
            const pending = pendingRequests.get(id)
            if (pending) {
              window.clearTimeout(pending.timeout)
              pendingRequests.delete(id)
              pending.reject(new Error(message || 'Could not connect to the native service.'))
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
      reject(error instanceof Error ? error : new Error('Could not send the request to the native service.'))
    }
  })
}

async function requestNativeOperation(
  method: string,
  argumentsJson: Record<string, unknown> = {},
  timeoutMs = 15_000,
): Promise<unknown> {
  const { webkitHandler, androidHandler, cefQuery } = getNativeHandlers()
  if (!webkitHandler && !androidHandler && !cefQuery) {
    return Promise.reject(new Error('Native service is not available.'))
  }

  const id = `${Date.now()}-${++nextRequestId}`
  return new Promise<unknown>((resolve, reject) => {
    const timeout = window.setTimeout(() => {
      pendingRequests.delete(id)
      reject(new Error('No response from the native service.'))
    }, timeoutMs)
    pendingRequests.set(id, {
      resolve,
      reject,
      timeout,
    })

    try {
      const request = { id, method, ...argumentsJson }
      if (cefQuery) {
        cefQuery({
          request: JSON.stringify(request),
          onSuccess: (response) => {
            try {
              resolveNativeReply(id, JSON.parse(response))
            } catch {
              resolveNativeReply(id, null)
            }
          },
          onFailure: (_code, message) => {
            const pending = pendingRequests.get(id)
            if (pending) {
              window.clearTimeout(pending.timeout)
              pendingRequests.delete(id)
              pending.reject(new Error(message || 'Could not connect to the native service.'))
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
      reject(error instanceof Error ? error : new Error('Could not send the request to the native service.'))
    }
  })
}

function asObject(value: unknown): Record<string, unknown> {
  return value && typeof value === 'object' ? (value as Record<string, unknown>) : {}
}

export async function startSharing(): Promise<SharingStartInfo> {
  const reply = asObject(await requestNativeOperation('sharing_start'))
  return {
    success: Boolean(reply.success),
    deviceId: String(reply.deviceId ?? ''),
    deviceName: String(reply.deviceName ?? ''),
    platform: String(reply.platform ?? ''),
    fingerprint: String(reply.fingerprint ?? ''),
    receiveDir: String(reply.receiveDir ?? ''),
  }
}

export async function listDevices(): Promise<SharingDeviceInfo[]> {
  const reply = asObject(await requestNativeOperation('sharing_devices'))
  const devices = Array.isArray(reply.devices) ? reply.devices : []
  return devices.map((value) => {
    const device = asObject(value)
    return {
      id: String(device.id ?? ''),
      name: String(device.name ?? ''),
      platform: String(device.platform ?? ''),
      address: String(device.address ?? ''),
      transferPort: Number(device.transferPort ?? 47778),
      fingerprint: String(device.fingerprint ?? ''),
      paired: Boolean(device.paired),
    }
  })
}

export async function pickNativeFiles(): Promise<PickedItem[]> {
  const reply = asObject(await requestNativeOperation('pick_files'))
  const paths = Array.isArray(reply.paths) ? reply.paths : []
  return paths.map((value) => {
    const item = asObject(value)
    return {
      path: String(item.path ?? ''),
      name: String(item.name ?? ''),
      size: Number(item.size ?? 0),
      kind: item.kind === 'folder' ? 'folder' : 'file',
    } as PickedItem
  }).filter((item) => item.path.length > 0)
}

export async function pickNativeFolder(): Promise<PickedItem[]> {
  const reply = asObject(await requestNativeOperation('pick_folder'))
  const paths = Array.isArray(reply.paths) ? reply.paths : []
  return paths.map((value) => {
    const item = asObject(value)
    return {
      path: String(item.path ?? ''),
      name: String(item.name ?? ''),
      size: Number(item.size ?? 0),
      kind: item.kind === 'folder' ? 'folder' : 'file',
    } as PickedItem
  }).filter((item) => item.path.length > 0)
}

export async function sendNativeFiles(paths: string[], deviceIds: string[]): Promise<string[]> {
  const reply = asObject(await requestNativeOperation('sharing_send', { paths, deviceIds }))
  const ids = Array.isArray(reply.transferIds) ? reply.transferIds : []
  return ids.map((value) => String(value)).filter((value) => value.length > 0)
}

export async function cancelNativeTransfer(transferId: string): Promise<boolean> {
  const reply = asObject(await requestNativeOperation('sharing_cancel', { transferId }))
  return Boolean(reply.success)
}

export async function retryNativeTransfer(transferId: string): Promise<boolean> {
  const reply = asObject(await requestNativeOperation('sharing_retry', { transferId }))
  return Boolean(reply.success)
}

export async function dismissNativeTransfer(transferId: string): Promise<boolean> {
  const reply = asObject(await requestNativeOperation('sharing_dismiss', { transferId }))
  return Boolean(reply.success)
}

export async function clearFinishedNativeTransfers(): Promise<number> {
  const reply = asObject(await requestNativeOperation('sharing_clear_finished'))
  return Number(reply.removed ?? 0)
}

export async function listNativeTransfers(): Promise<TransferProgressInfo[]> {
  const reply = asObject(await requestNativeOperation('sharing_transfers'))
  const transfers = Array.isArray(reply.transfers) ? reply.transfers : []
  return transfers.map((value) => asObject(value) as unknown as TransferProgressInfo)
}

export async function listNativeIncoming(): Promise<IncomingOfferInfo[]> {
  const reply = asObject(await requestNativeOperation('sharing_incoming'))
  const offers = Array.isArray(reply.offers) ? reply.offers : []
  return offers.map((value) => asObject(value) as unknown as IncomingOfferInfo)
}

export async function respondNativeIncoming(incomingId: string, accept: boolean): Promise<void> {
  await requestNativeOperation('respond_incoming', { incomingId, accept })
}

export async function requestNativePairing(deviceId: string): Promise<boolean> {
  const reply = asObject(await requestNativeOperation('sharing_pair', { deviceId }))
  return Boolean(reply.success)
}

export async function respondNativePairing(incomingId: string, accept: boolean): Promise<void> {
  await requestNativeOperation('respond_pairing', { incomingId, accept })
}

export async function unpairNativeDevice(deviceId: string): Promise<boolean> {
  const reply = asObject(await requestNativeOperation('sharing_unpair', { deviceId }))
  return Boolean(reply.success)
}

export async function setNativeReceiveDir(path: string): Promise<SetReceiveDirResult> {
  const reply = asObject(await requestNativeOperation('sharing_set_receive_dir', { path }))
  return {
    success: Boolean(reply.success),
    receiveDir: String(reply.receiveDir ?? ''),
    error: String(reply.error ?? ''),
  }
}

export async function listGalleryFiles(): Promise<GalleryFileInfo[]> {
  const reply = asObject(await requestNativeOperation('gallery_list', {}, 60_000))
  const files = Array.isArray(reply.files) ? reply.files : []
  return files.map((value) => {
    const file = asObject(value)
    const category = String(file.category ?? 'other')
    return {
      name: String(file.name ?? ''),
      path: String(file.path ?? ''),
      category: category === 'image' || category === 'video' || category === 'document' ? category : 'other',
      size: Number(file.size ?? 0),
      modifiedMs: Number(file.modified ?? 0),
      mime: String(file.mime ?? ''),
      thumb: file.thumb ? String(file.thumb) : null,
    }
  })
}

export async function saveGalleryFiles(paths: string[]): Promise<GallerySaveResult[]> {
  const reply = asObject(await requestNativeOperation('gallery_save', { paths }, 120_000))
  const results = Array.isArray(reply.results) ? reply.results : []
  return results.map((value) => {
    const result = asObject(value)
    const status = String(result.status ?? 'error')
    return {
      path: String(result.path ?? ''),
      status: status === 'saved' || status === 'exists' ? status : 'error',
      message: String(result.message ?? ''),
    }
  })
}

export async function deleteGalleryFiles(paths: string[]): Promise<GalleryDeleteResult[]> {
  const reply = asObject(await requestNativeOperation('gallery_delete', { paths }, 60_000))
  const results = Array.isArray(reply.results) ? reply.results : []
  return results.map((value) => {
    const result = asObject(value)
    return {
      path: String(result.path ?? ''),
      success: Boolean(result.success),
      message: String(result.message ?? ''),
    }
  })
}

export async function readGalleryText(path: string): Promise<{ text: string; truncated: boolean }> {
  const reply = asObject(await requestNativeOperation('gallery_read_text', { path }, 60_000))
  return {
    text: String(reply.text ?? ''),
    truncated: Boolean(reply.truncated),
  }
}

export function galleryPreviewUrl(relativePath: string): string {
  const encoded = relativePath
    .split('/')
    .filter((segment) => segment.length > 0)
    .map((segment) => encodeURIComponent(segment))
    .join('/')
  return `https://appassets.androidplatform.net/received/${encoded}`
}