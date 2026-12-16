export type AuthMethod = 'login' | 'register'

export interface AuthReply {
  success: boolean
  message: string
}

export interface SharingDeviceInfo {
  id: string
  name: string
  platform: string
  address: string
  transferPort: number
  fingerprint: string
  paired: boolean
}

export interface SharingStartInfo {
  success: boolean
  deviceId: string
  deviceName: string
  platform: string
  fingerprint: string
  receiveDir: string
}

export interface PickedItem {
  path: string
  name: string
  size: number
  kind: 'file' | 'folder'
}

export interface TransferProgressInfo {
  transferId: string
  groupId: string
  peerId: string
  peerName: string
  outgoing: boolean
  status: string
  totalBytes: number
  transferredBytes: number
  bytesPerSecond: number
  etaSeconds: number
  currentItem: string
  error: string
}

export interface IncomingOfferItem {
  relativePath: string
  size: number
  directory: boolean
}

export interface IncomingOfferInfo {
  incomingId: string
  transferId: string
  senderId: string
  senderName: string
  fingerprint: string
  totalBytes: number
  items: IncomingOfferItem[]
}

export interface PairingRequestInfo {
  incomingId: string
  peerId: string
  peerName: string
  fingerprint: string
  code: string
  outgoing: boolean
}

export type NativeEvent =
  | { kind: 'progress'; progress: TransferProgressInfo }
  | { kind: 'incoming_offer'; offer: IncomingOfferInfo; progress?: TransferProgressInfo }
  | { kind: 'incoming_resolved'; offer: IncomingOfferInfo; progress: TransferProgressInfo }
  | { kind: 'pairing_request'; pairing: PairingRequestInfo }
  | { kind: 'pairing_resolved'; pairing: PairingRequestInfo }
  | { kind: 'paired'; peerId: string; peerName: string; fingerprint: string }
  | { kind: 'unpaired'; peerId: string; peerName: string }
  | { kind: 'devices_changed' }

export type GalleryCategory = 'image' | 'video' | 'document' | 'other'

export interface GalleryFileInfo {
  name: string
  path: string
  category: GalleryCategory
  size: number
  modifiedMs: number
  mime: string
  thumb: string | null
}

export interface GallerySaveResult {
  path: string
  status: 'saved' | 'exists' | 'error'
  message: string
}

export interface GalleryDeleteResult {
  path: string
  success: boolean
  message: string
}

export interface SetReceiveDirResult {
  success: boolean
  receiveDir: string
  error: string
}

export type ViewName = 'devices' | 'send' | 'receive' | 'transfers' | 'gallery' | 'settings'

export type TransferStatus =
  | 'pending'
  | 'waiting_approval'
  | 'preparing'
  | 'transferring'
  | 'completed'
  | 'failed'
  | 'cancelled'

export interface Message {
  kind: 'success' | 'error'
  text: string
}