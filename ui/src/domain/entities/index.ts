import type { SharingDeviceInfo, GalleryCategory, GalleryFileInfo, TransferProgressInfo, PairingRequestInfo, IncomingOfferInfo, IncomingOfferItem } from '../types'

export class Device {
  constructor(
    public readonly id: string,
    public readonly name: string,
    public readonly platform: string,
    public readonly address: string,
    public readonly transferPort: number,
    public readonly fingerprint: string,
    public readonly paired: boolean
  ) {}

  static fromSharingDeviceInfo(info: SharingDeviceInfo): Device {
    return new Device(
      info.id,
      info.name,
      info.platform,
      info.address,
      info.transferPort,
      info.fingerprint,
      info.paired
    )
  }

  get isMobile(): boolean {
    return /android|iphone|ipad|ios|phone/i.test(this.platform)
  }

  get typeLabel(): string {
    return this.isMobile ? 'Mobile device' : 'Computer'
  }

  get shortFingerprint(): string {
    return this.fingerprint ? this.fingerprint.slice(0, 12) : 'unknown'
  }
}

export class GalleryFile {
  constructor(
    public readonly name: string,
    public readonly path: string,
    public readonly category: GalleryCategory,
    public readonly size: number,
    public readonly modifiedMs: number,
    public readonly mime: string,
    public readonly thumb: string | null
  ) {}

  static fromGalleryFileInfo(info: GalleryFileInfo): GalleryFile {
    return new GalleryFile(
      info.name,
      info.path,
      info.category,
      info.size,
      info.modifiedMs,
      info.mime,
      info.thumb
    )
  }

  get isTextLike(): boolean {
    return this.mime.startsWith('text/') || this.mime === 'application/json'
  }

  get formattedSize(): string {
    return formatBytes(this.size)
  }

  get formattedModified(): string {
    if (!this.modifiedMs) return ''
    return new Date(this.modifiedMs).toLocaleDateString()
  }
}

export class Transfer {
  constructor(
    public readonly transferId: string,
    public readonly groupId: string,
    public readonly peerId: string,
    public readonly peerName: string,
    public readonly outgoing: boolean,
    public readonly status: string,
    public readonly totalBytes: number,
    public readonly transferredBytes: number,
    public readonly bytesPerSecond: number,
    public readonly etaSeconds: number,
    public readonly currentItem: string,
    public readonly error: string
  ) {}

  static fromTransferProgressInfo(info: TransferProgressInfo): Transfer {
    return new Transfer(
      info.transferId,
      info.groupId,
      info.peerId,
      info.peerName,
      info.outgoing,
      info.status,
      info.totalBytes,
      info.transferredBytes,
      info.bytesPerSecond,
      info.etaSeconds,
      info.currentItem,
      info.error
    )
  }

  get percent(): number {
    if (this.totalBytes > 0) {
      return Math.min(100, Math.round((this.transferredBytes / this.totalBytes) * 100))
    }
    return this.status === 'completed' ? 100 : 0
  }

  get isActive(): boolean {
    return ['pending', 'waiting_approval', 'preparing', 'transferring'].includes(this.status)
  }

  get isTerminal(): boolean {
    return ['completed', 'failed', 'cancelled'].includes(this.status)
  }

  get isFailed(): boolean {
    return this.status === 'failed' || this.status === 'cancelled'
  }

  get isRetryable(): boolean {
    return this.outgoing && this.isFailed
  }

  get statusLabel(): string {
    const labels: Record<string, string> = {
      pending: 'Starting…',
      waiting_approval: 'Waiting for approval…',
      preparing: 'Preparing…',
      transferring: 'Transferring…',
      completed: 'Completed',
      failed: 'Failed',
      cancelled: 'Cancelled',
    }
    return labels[this.status] ?? this.status
  }

  get statusIcon(): string {
    if (this.status === 'completed') return 'CheckCircle2'
    if (this.status === 'failed') return 'AlertTriangle'
    if (this.status === 'cancelled') return 'Ban'
    return this.outgoing ? 'ArrowUpFromLine' : 'ArrowDownToLine'
  }

  get formattedEta(): string {
    if (this.etaSeconds < 0 || !Number.isFinite(this.etaSeconds)) return ''
    if (this.etaSeconds < 60) return `${Math.ceil(this.etaSeconds)}s remaining`
    const minutes = Math.floor(this.etaSeconds / 60)
    const rest = Math.ceil(this.etaSeconds % 60)
    return minutes >= 60
      ? `${Math.floor(minutes / 60)}h ${minutes % 60}m remaining`
      : `${minutes}m ${rest}s remaining`
  }
}

export class PairingRequest {
  constructor(
    public readonly incomingId: string,
    public readonly peerId: string,
    public readonly peerName: string,
    public readonly fingerprint: string,
    public readonly code: string,
    public readonly outgoing: boolean
  ) {}

  static fromPairingRequestInfo(info: PairingRequestInfo): PairingRequest {
    return new PairingRequest(
      info.incomingId,
      info.peerId,
      info.peerName,
      info.fingerprint,
      info.code,
      info.outgoing
    )
  }

  get shortFingerprint(): string {
    return this.fingerprint ? this.fingerprint.slice(0, 12) : 'unknown'
  }
}

export class IncomingOffer {
  constructor(
    public readonly incomingId: string,
    public readonly transferId: string,
    public readonly senderId: string,
    public readonly senderName: string,
    public readonly fingerprint: string,
    public readonly totalBytes: number,
    public readonly items: IncomingOfferItem[]
  ) {}

  static fromIncomingOfferInfo(info: IncomingOfferInfo): IncomingOffer {
    return new IncomingOffer(
      info.incomingId,
      info.transferId,
      info.senderId,
      info.senderName,
      info.fingerprint,
      info.totalBytes,
      info.items
    )
  }
}

export class PickedItemEntity {
  constructor(
    public readonly path: string,
    public readonly name: string,
    public readonly size: number,
    public readonly kind: 'file' | 'folder'
  ) {}

  static fromPickedItem(item: { path: string; name: string; size: number; kind: 'file' | 'folder' }): PickedItemEntity {
    return new PickedItemEntity(item.path, item.name, item.size, item.kind)
  }
}

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}