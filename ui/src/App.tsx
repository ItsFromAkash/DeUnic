import { memo, useCallback, useEffect, useMemo, useRef, useState, type DragEvent, type FormEvent } from 'react'
import {
  AlertTriangle,
  ArrowDownToLine,
  ArrowRight,
  ArrowUpFromLine,
 Ban,
  Check,
  CheckCircle2,
  ChevronRight,
  Eye,
  EyeOff,
  File,
  FileText,
  Film,
  Folder,
  Images,
  Laptop,
  LockKeyhole,
  MonitorSmartphone,
  Plus,
  RefreshCw,
  RotateCcw,
  Save,
  Search,
  Send,
  Settings,
  ShieldCheck,
  Smartphone,
  Trash2,
  Unlock,
  Upload,
  User,
  LogOut,
  Wifi,
  X,
} from 'lucide-react'
import {
  cancelNativeTransfer,
  clearFinishedNativeTransfers,
  deleteGalleryFiles,
  dismissNativeTransfer,
  galleryPreviewUrl,
  listDevices,
  listGalleryFiles,
  listNativeIncoming,
  listNativeTransfers,
  pickNativeFiles,
  pickNativeFolder,
  readGalleryText,
  requestAuthentication,
  requestNativePairing,
  respondNativeIncoming,
  respondNativePairing,
  retryNativeTransfer,
  saveGalleryFiles,
  sendNativeFiles,
  setNativeReceiveDir,
  startSharing,
  subscribeNativeEvents,
  unpairNativeDevice,
  type AuthMethod,
  type GalleryCategory,
  type GalleryFileInfo,
  type IncomingOfferInfo,
  type NativeEvent,
  type PairingRequestInfo,
  type PickedItem,
  type SharingDeviceInfo,
  type SharingStartInfo,
  type TransferProgressInfo,
} from '@/bridge'
import logoGlyph from './assets/logo-glyph.svg'
import './App.css'

type Message = {
  kind: 'success' | 'error'
  text: string
}

type SelectedItem = PickedItem

function formatBytes(bytes: number) {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}

function formatEta(seconds: number) {
  if (seconds < 0 || !Number.isFinite(seconds)) return ''
  if (seconds < 60) return `${Math.ceil(seconds)}s remaining`
  const minutes = Math.floor(seconds / 60)
  const rest = Math.ceil(seconds % 60)
  return minutes >= 60
    ? `${Math.floor(minutes / 60)}h ${minutes % 60}m remaining`
    : `${minutes}m ${rest}s remaining`
}

function shortFingerprint(fingerprint: string) {
  return fingerprint ? fingerprint.slice(0, 12) : 'unknown'
}

function deviceTypeLabel(platform: string) {
  return /android|iphone|ipad|ios|phone/i.test(platform) ? 'Mobile device' : 'Computer'
}

function deviceIcon(platform: string) {
  return /android|iphone|ipad|ios|phone/i.test(platform) ? <Smartphone size={22} /> : <Laptop size={22} />
}

const STATUS_LABELS: Record<string, string> = {
  pending: 'Starting…',
  waiting_approval: 'Waiting for approval…',
  preparing: 'Preparing…',
  transferring: 'Transferring…',
  completed: 'Completed',
  failed: 'Failed',
  cancelled: 'Cancelled',
}

function errorText(error: unknown) {
  return error instanceof Error ? error.message : 'Could not connect to the service.'
}

const ACCOUNT_STORAGE_KEY = 'deunic.accountEmail'

function loadAccountEmail(): string {
  try {
    return window.localStorage.getItem(ACCOUNT_STORAGE_KEY) ?? ''
  } catch {
    return ''
  }
}

function saveAccountEmail(email: string) {
  try {
    if (email) window.localStorage.setItem(ACCOUNT_STORAGE_KEY, email)
    else window.localStorage.removeItem(ACCOUNT_STORAGE_KEY)
  } catch {
    // DOM storage may be unavailable (e.g. Android WebView); the optional
    // account then simply stays signed in for this session only.
  }
}

export function App() {
  const [accountEmail, setAccountEmail] = useState(loadAccountEmail)
  const [accountOpen, setAccountOpen] = useState(false)

  return (
    <>
      <SharingApp accountEmail={accountEmail} onOpenAccount={() => setAccountOpen(true)} />
      {accountOpen && (
        <AccountDialog
          accountEmail={accountEmail}
          onClose={() => setAccountOpen(false)}
          onSignedIn={(email) => {
            saveAccountEmail(email)
            setAccountEmail(email)
            setAccountOpen(false)
          }}
          onSignOut={() => {
            saveAccountEmail('')
            setAccountEmail('')
            setAccountOpen(false)
          }}
        />
      )}
    </>
  )
}

function AccountDialog({
  accountEmail,
  onClose,
  onSignedIn,
  onSignOut,
}: {
  accountEmail: string
  onClose: () => void
  onSignedIn: (email: string) => void
  onSignOut: () => void
}) {
  const [mode, setMode] = useState<AuthMethod>('login')
  const [email, setEmail] = useState('')
  const [password, setPassword] = useState('')
  const [confirmPassword, setConfirmPassword] = useState('')
  const [showPassword, setShowPassword] = useState(false)
  const [isSubmitting, setIsSubmitting] = useState(false)
  const [message, setMessage] = useState<Message | null>(null)
  const submitInProgress = useRef(false)

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (submitInProgress.current) return
    setMessage(null)
    if (mode === 'register' && password !== confirmPassword) {
      setMessage({ kind: 'error', text: 'Passwords do not match.' })
      return
    }
    submitInProgress.current = true
    setIsSubmitting(true)
    try {
      const result = await requestAuthentication(mode, email.trim(), password)
      if (result.success) {
        onSignedIn(email.trim())
        return
      }
      setMessage({ kind: 'error', text: result.message })
    } catch (error) {
      setMessage({
        kind: 'error',
        text: errorText(error),
      })
    } finally {
      submitInProgress.current = false
      setIsSubmitting(false)
    }
  }

  function changeMode(nextMode: AuthMethod) {
    setMode(nextMode)
    setMessage(null)
    setPassword('')
    setConfirmPassword('')
  }

  return (
    <div className="account-overlay" onClick={onClose} role="presentation">
      <section
        aria-label="DeUnic account"
        aria-modal="true"
        className="account-dialog"
        onClick={(event) => event.stopPropagation()}
        role="dialog"
      >
        <button aria-label="Close" className="icon-button account-close" onClick={onClose} type="button">
          <X size={17} />
        </button>
        {accountEmail ? (
          <div className="account-signed">
            <span className="account-avatar">{accountEmail.charAt(0).toUpperCase()}</span>
            <h2>{accountEmail}</h2>
            <p>You are signed in. File sharing does not require an account.</p>
            <small>Account is optional — file sharing works without signing in.</small>
            <button className="submit-button" onClick={onClose} type="button">
              <span>Continue sharing</span>
              <ArrowRight size={18} />
            </button>
            <button className="ghost-button" onClick={onSignOut} type="button">
              <LogOut size={15} />Sign out
            </button>
          </div>
        ) : (
          <>
            <section className="form-panel">
          <div className="mobile-brand">
            <span className="brand-mark"><img className="brand-logo" src={logoGlyph} alt="" /></span><span>DeUnic</span>
          </div>
          <div className="form-heading">
            <span className="form-icon"><LockKeyhole size={22} /></span>
            <h2>{mode === 'login' ? 'Welcome back' : 'Create account'}</h2>
            <p>{mode === 'login' ? 'Sign in to your DeUnic account.' : 'Create your DeUnic account.'}</p>
          </div>

          <div className="mode-switch" role="tablist">
            <button aria-selected={mode === 'login'} className={mode === 'login' ? 'mode-tab active' : 'mode-tab'} onClick={() => changeMode('login')} role="tab" type="button">Sign in</button>
            <button aria-selected={mode === 'register'} className={mode === 'register' ? 'mode-tab active' : 'mode-tab'} onClick={() => changeMode('register')} role="tab" type="button">Register</button>
          </div>

          <form className="auth-form" onSubmit={handleSubmit}>
            <div className="form-group">
              <div className="form-row">
                <label className="field-label" htmlFor="email">Email</label>
                <input autoComplete="email" id="email" name="email" onChange={(event) => setEmail(event.target.value)} placeholder="name@example.com" required type="email" value={email} />
              </div>
              <div className="form-row">
                <label className="field-label" htmlFor="password">Password</label>
                <input autoComplete={mode === 'login' ? 'current-password' : 'new-password'} id="password" minLength={8} name="password" onChange={(event) => setPassword(event.target.value)} placeholder="Required" required type={showPassword ? 'text' : 'password'} value={password} />
                <button aria-label={showPassword ? 'Hide password' : 'Show password'} className="password-toggle" onClick={() => setShowPassword((visible) => !visible)} type="button">
                  {showPassword ? <EyeOff size={18} /> : <Eye size={18} />}
                </button>
              </div>
              {mode === 'register' && (
                <div className="form-row">
                  <label className="field-label" htmlFor="confirm">Verify</label>
                  <input autoComplete="new-password" id="confirm" minLength={8} onChange={(event) => setConfirmPassword(event.target.value)} placeholder="Repeat password" required type={showPassword ? 'text' : 'password'} value={confirmPassword} />
                </div>
              )}
            </div>
            {message && <div className={`feedback feedback-${message.kind}`} role="status">{message.kind === 'success' && <CheckCircle2 size={18} />}<span>{message.text}</span></div>}
            <button className="submit-button" disabled={isSubmitting} type="submit">
              <span>{isSubmitting ? 'Please wait...' : mode === 'login' ? 'Sign in' : 'Create account'}</span>
              {!isSubmitting && <ArrowRight size={18} />}
              {isSubmitting && <span className="loading-spinner" />}
            </button>
          </form>
            <p className="account-note">
              An account is not required — file sharing works without signing in.
              <small>Optional account for future premium features. Sharing needs no sign-in.</small>
            </p>
            <button className="ghost-button" onClick={onClose} type="button">
              Continue without an account
            </button>
            </section>
          </>
        )}
      </section>
    </div>
  )
}

const DeviceCard = memo(
  function DeviceCard({
    device,
    focused,
    onPair,
    onSelect,
    onUnpair,
    selected,
  }: {
    device: SharingDeviceInfo
    focused: boolean
    onPair: (device: SharingDeviceInfo) => void
    onSelect: (device: SharingDeviceInfo) => void
    onUnpair: (device: SharingDeviceInfo) => void
    selected: boolean
  }) {
    return (
      <div className={selected ? 'device-card selected' : focused ? 'device-card focused' : 'device-card'}>
        <button aria-pressed={selected} className="device-select" onClick={() => onSelect(device)} type="button">
          <span className="device-icon">{deviceIcon(device.platform)}</span>
          <span className="device-copy">
            <strong>{device.name}</strong>
            <small>{device.platform} · {device.paired ? 'Paired' : 'Not paired'}</small>
          </span>
          <span className="online-dot" title="Available"><Wifi size={13} /></span>
        </button>
        <div className="device-actions">
          {device.paired ? (
            <button className="unpair-button" onClick={() => onUnpair(device)} type="button"><Unlock size={13} />Unpair</button>
          ) : (
            <button className="pair-button" onClick={() => onPair(device)} type="button"><ShieldCheck size={13} />Pair</button>
          )}
        </div>
      </div>
    )
  },
  (prev, next) =>
    prev.selected === next.selected &&
    prev.focused === next.focused &&
    prev.device.id === next.device.id &&
    prev.device.name === next.device.name &&
    prev.device.platform === next.device.platform &&
    prev.device.address === next.device.address &&
    prev.device.transferPort === next.device.transferPort &&
    prev.device.fingerprint === next.device.fingerprint &&
    prev.device.paired === next.device.paired,
)

const TransferCard = memo(function TransferCard({
  onCancel,
  onDismiss,
  onRetry,
  transfer,
}: {
  onCancel: (transferId: string) => void
  onDismiss: (transferId: string) => void
  onRetry: (transferId: string) => void
  transfer: TransferProgressInfo
}) {
  const percent = transfer.totalBytes > 0
    ? Math.min(100, Math.round((transfer.transferredBytes / transfer.totalBytes) * 100))
    : transfer.status === 'completed' ? 100 : 0
  const active = ['pending', 'waiting_approval', 'preparing', 'transferring'].includes(transfer.status)
  const terminal = ['completed', 'failed', 'cancelled'].includes(transfer.status)
  const failed = transfer.status === 'failed' || transfer.status === 'cancelled'
  // Only the sender can re-send; a receiver whose incoming transfer failed
  // can only dismiss it and ask the sender to send again.
  const retryable = transfer.outgoing && failed
  const stateClass = transfer.status === 'completed'
    ? 'transfer-card transfer-completed'
    : transfer.status === 'failed'
      ? 'transfer-card transfer-failed'
      : transfer.status === 'cancelled'
        ? 'transfer-card transfer-cancelled'
        : 'transfer-card'
  const statusIcon = transfer.status === 'completed'
    ? <CheckCircle2 size={18} />
    : transfer.status === 'failed'
      ? <AlertTriangle size={18} />
      : transfer.status === 'cancelled'
        ? <Ban size={18} />
        : transfer.outgoing ? <ArrowUpFromLine size={18} /> : <ArrowDownToLine size={18} />
  return (
    <article className={stateClass}>
      <div className="transfer-meta">
        <span className="item-icon transfer-status-icon">{statusIcon}</span>
        <div>
          <strong>{transfer.currentItem || transfer.peerName}</strong>
          <small>{transfer.outgoing ? 'Sending to' : 'Receiving from'} {transfer.peerName} · {formatBytes(transfer.transferredBytes)} / {formatBytes(transfer.totalBytes)}</small>
        </div>
        {terminal && (
          <button
            aria-label={`Dismiss ${transfer.currentItem || transfer.peerName}`}
            className="transfer-dismiss"
            onClick={() => onDismiss(transfer.transferId)}
            type="button"
          >
            <X size={15} />
          </button>
        )}
      </div>
      {active ? (
        <>
          <div className="progress-track"><span style={{ transform: `scaleX(${percent / 100})` }} /></div>
          <div className="progress-meta">
            <span>{STATUS_LABELS[transfer.status] ?? transfer.status}{transfer.currentItem ? ` · ${transfer.currentItem}` : ''}</span>
            <span>{percent}%{transfer.bytesPerSecond > 0 ? ` · ${formatBytes(transfer.bytesPerSecond)}/s` : ''}{transfer.etaSeconds >= 0 ? ` · ${formatEta(transfer.etaSeconds)}` : ''}</span>
          </div>
        </>
      ) : (
        <div className="progress-meta">
          <span className="status-pill">{STATUS_LABELS[transfer.status] ?? transfer.status}</span>
          <span>{transfer.status === 'completed' ? 'All files transferred' : `${formatBytes(transfer.transferredBytes)} / ${formatBytes(transfer.totalBytes)}`}</span>
        </div>
      )}
      {failed && (
        <p className="transfer-error" role="status">
          {transfer.error || (transfer.status === 'failed' ? 'Transfer failed.' : 'Transfer cancelled.')}
        </p>
      )}
      {(active || retryable) && (
        <div className="transfer-actions">
          {active && (
            <button className="mini-button cancel-button" onClick={() => onCancel(transfer.transferId)} type="button"><Ban size={13} />Cancel</button>
          )}
          {retryable && (
            <button className="mini-button retry-button" onClick={() => onRetry(transfer.transferId)} type="button"><RotateCcw size={13} />Retry</button>
          )}
        </div>
      )}
    </article>
  )
})

function isTextLikeFile(file: GalleryFileInfo): boolean {
  return file.mime.startsWith('text/') || file.mime === 'application/json'
}

function formatModified(ms: number): string {
  if (!ms) return ''
  return new Date(ms).toLocaleDateString()
}

const GALLERY_CATEGORIES: { id: GalleryCategory | 'all'; label: string }[] = [
  { id: 'all', label: 'All' },
  { id: 'image', label: 'Images' },
  { id: 'video', label: 'Videos' },
  { id: 'document', label: 'Documents' },
  { id: 'other', label: 'Other' },
]

const GalleryCard = memo(function GalleryCard({
  file,
  selected,
  onOpen,
  onToggle,
}: {
  file: GalleryFileInfo
  selected: boolean
  onOpen: (file: GalleryFileInfo) => void
  onToggle: (path: string) => void
}) {
  return (
    <article className={selected ? 'gallery-card selected' : 'gallery-card'}>
      <button className="gallery-thumb" onClick={() => onOpen(file)} type="button" aria-label={`Preview ${file.name}`}>
        {file.thumb ? (
          <img src={file.thumb} alt="" loading="lazy" />
        ) : (
          <span className="gallery-thumb-icon">{file.category === 'image' ? <Images size={26} /> : file.category === 'video' ? <Film size={26} /> : file.category === 'document' ? <FileText size={26} /> : <File size={26} />}</span>
        )}
      </button>
      <button
        className={selected ? 'gallery-select active' : 'gallery-select'}
        onClick={() => onToggle(file.path)}
        type="button"
        aria-pressed={selected}
        aria-label={selected ? `Deselect ${file.name}` : `Select ${file.name}`}
      >
        {selected && <Check size={14} />}
      </button>
      <div className="gallery-meta">
        <strong title={file.name}>{file.name}</strong>
        <small>{formatBytes(file.size)}{file.modifiedMs ? ` · ${formatModified(file.modifiedMs)}` : ''}</small>
      </div>
    </article>
  )
}, (previous, next) =>
  previous.selected === next.selected &&
  previous.file.path === next.file.path &&
  previous.file.name === next.file.name &&
  previous.file.category === next.file.category &&
  previous.file.size === next.file.size &&
  previous.file.modifiedMs === next.file.modifiedMs &&
  previous.file.thumb === next.file.thumb,
)

function SharingApp({ accountEmail, onOpenAccount }: { accountEmail: string; onOpenAccount: () => void }) {
  const [activeView, setActiveView] = useState<'devices' | 'send' | 'receive' | 'transfers' | 'gallery' | 'settings'>('devices')
  const [deviceInfo, setDeviceInfo] = useState<SharingStartInfo | null>(null)
  const [devices, setDevices] = useState<SharingDeviceInfo[]>([])
  const [selectedDevices, setSelectedDevices] = useState<string[]>([])
  const [selectedItems, setSelectedItems] = useState<SelectedItem[]>([])
  const [search, setSearch] = useState('')
  const [isDragging, setIsDragging] = useState(false)
  const [message, setMessage] = useState('')
  const [transfers, setTransfers] = useState<TransferProgressInfo[]>([])
  const [incomingOffers, setIncomingOffers] = useState<IncomingOfferInfo[]>([])
  const [pairingIncoming, setPairingIncoming] = useState<PairingRequestInfo[]>([])
  const [pairingOutgoing, setPairingOutgoing] = useState<PairingRequestInfo | null>(null)
  const [pickerBusy, setPickerBusy] = useState(false)
  const [focusedDeviceId, setFocusedDeviceId] = useState('')
  const [receiveDirBusy, setReceiveDirBusy] = useState(false)
  const [galleryFiles, setGalleryFiles] = useState<GalleryFileInfo[]>([])
  const [galleryLoading, setGalleryLoading] = useState(false)
  const [galleryError, setGalleryError] = useState('')
  const [galleryCategoryFilter, setGalleryCategoryFilter] = useState<GalleryCategory | 'all'>('all')
  const [gallerySelected, setGallerySelected] = useState<string[]>([])
  const [previewFile, setPreviewFile] = useState<GalleryFileInfo | null>(null)
  const [previewText, setPreviewText] = useState<{ text: string; truncated: boolean } | null>(null)
  const [previewTextLoading, setPreviewTextLoading] = useState(false)
  const [previewSaveMessage, setPreviewSaveMessage] = useState('')
  const [videoBlobUrl, setVideoBlobUrl] = useState<string | null>(null)
  const [savingGallery, setSavingGallery] = useState(false)
  const [deletingGallery, setDeletingGallery] = useState(false)
  const [confirmingDelete, setConfirmingDelete] = useState<string[] | null>(null)
  const previewRequestRef = useRef(0)
  const isAndroid = deviceInfo?.platform === 'Android'

  const refreshDevices = useCallback(async () => {
    try {
      const list = await listDevices()
      setDevices(list)
      setSelectedDevices((current) => {
        const available = new Set(list.map((device) => device.id))
        return current.filter((id) => available.has(id))
      })
    } catch {
      setDevices([])
    }
  }, [])

  const refreshTransfers = useCallback(async () => {
    try {
      setTransfers(await listNativeTransfers())
    } catch {
      // Keep last known state; event stream will update it.
    }
  }, [])

  const refreshIncoming = useCallback(async () => {
    try {
      setIncomingOffers(await listNativeIncoming())
    } catch {
      // Keep last known state; event stream will update it.
    }
  }, [])

  const upsertTransfer = useCallback((progress: TransferProgressInfo) => {
    setTransfers((current) => {
      const index = current.findIndex((item) => item.transferId === progress.transferId)
      if (index === -1) return [progress, ...current]
      const next = [...current]
      next[index] = progress
      return next
    })
  }, [])

  const loadGallery = useCallback(async () => {
    setGalleryLoading(true)
    try {
      setGalleryFiles(await listGalleryFiles())
      setGalleryError('')
    } catch {
      setGalleryError('Could not load downloaded files.')
    } finally {
      setGalleryLoading(false)
    }
  }, [])

  // Videos cannot seek in the intercepted asset stream, so load the file as a
  // Blob and play from an object URL (seekable, fully buffered by the WebView).
  useEffect(() => {
    if (!previewFile || previewFile.category !== 'video' || previewFile.size > 64 * 1024 * 1024) {
      return
    }
    let cancelled = false
    let objectUrl = ''
    void (async () => {
      try {
        const response = await fetch(galleryPreviewUrl(previewFile.path))
        if (!response.ok) throw new Error('load failed')
        const blob = await response.blob()
        if (cancelled) return
        objectUrl = URL.createObjectURL(blob)
        setVideoBlobUrl(objectUrl)
      } catch {
        if (!cancelled) setVideoBlobUrl(null)
      }
    })()
    return () => {
      cancelled = true
      if (objectUrl) URL.revokeObjectURL(objectUrl)
      setVideoBlobUrl(null)
    }
  }, [previewFile])

  const chooseReceiveFolder = async () => {
    if (receiveDirBusy) return
    setReceiveDirBusy(true)
    try {
      const picked = await pickNativeFolder()
      const target = picked[0]?.path
      if (!target) return
      const result = await setNativeReceiveDir(target)
      if (result.success) {
        const applied = result.receiveDir || target
        setDeviceInfo((current) => (current ? { ...current, receiveDir: applied } : current))
        setMessage(`Downloads will be saved to ${applied}.`)
      } else {
        setMessage(result.error || 'Could not change the download folder.')
      }
    } catch {
      setMessage('Could not change the download folder.')
    } finally {
      setReceiveDirBusy(false)
    }
  }

  const saveSelectedToDevice = async (paths: string[], fromPreview: boolean) => {
    if (!paths.length || savingGallery) return
    setSavingGallery(true)
    try {
      const results = await saveGalleryFiles(paths)
      const saved = results.filter((result) => result.status === 'saved').length
      const exists = results.filter((result) => result.status === 'exists').length
      const failed = results.filter((result) => result.status === 'error')
      const parts: string[] = []
      if (saved > 0) parts.push(`Saved ${saved} to this device`)
      if (exists > 0) parts.push(`${exists} already on this device`)
      if (failed.length > 0) parts.push(`${failed.length} could not be saved: ${failed[0].message}`)
      const summary = parts.length ? `${parts.join(' · ')}.` : 'Nothing to save.'
      setMessage(summary)
      if (fromPreview) setPreviewSaveMessage(summary)
      const done = new Set(results.filter((result) => result.status !== 'error').map((result) => result.path))
      if (done.size > 0) {
        setGallerySelected((current) => current.filter((path) => !done.has(path)))
      }
    } catch {
      const summary = 'Could not save files to this device.'
      setMessage(summary)
      if (fromPreview) setPreviewSaveMessage(summary)
    } finally {
      setSavingGallery(false)
    }
  }

  const deleteSelectedFiles = async (paths: string[]) => {
    if (!paths.length || deletingGallery) return
    setDeletingGallery(true)
    try {
      const results = await deleteGalleryFiles(paths)
      const deleted = results.filter((result) => result.success)
      const failed = results.filter((result) => !result.success)
      setMessage(
        failed.length
          ? `Removed ${deleted.length} file(s); ${failed.length} could not be removed: ${failed[0].message}`
          : `Removed ${deleted.length} file(s) from DeUnic.`,
      )
      const removedPaths = new Set(deleted.map((result) => result.path))
      setGallerySelected((current) => current.filter((path) => !removedPaths.has(path)))
      if (previewFile && removedPaths.has(previewFile.path)) closeGalleryPreview()
      setConfirmingDelete(null)
      await loadGallery()
    } catch {
      setMessage('Could not remove the selected downloads.')
    } finally {
      setDeletingGallery(false)
    }
  }

  const toggleGallerySelected = useCallback((path: string) => {
    setGallerySelected((current) =>
      current.includes(path) ? current.filter((item) => item !== path) : [...current, path],
    )
  }, [])

  const openGalleryPreview = useCallback((file: GalleryFileInfo) => {
    const request = ++previewRequestRef.current
    setVideoBlobUrl(null)
    setPreviewFile(file)
    setPreviewText(null)
    setPreviewSaveMessage('')
    if (isTextLikeFile(file)) {
      setPreviewTextLoading(true)
      void (async () => {
        try {
          const result = await readGalleryText(file.path)
          if (previewRequestRef.current === request) setPreviewText(result)
        } catch {
          if (previewRequestRef.current === request) {
            setPreviewText({ text: 'Could not load this file for preview.', truncated: false })
          }
        } finally {
          if (previewRequestRef.current === request) setPreviewTextLoading(false)
        }
      })()
    }
  }, [])

  const closeGalleryPreview = () => {
    previewRequestRef.current++
    setVideoBlobUrl(null)
    setPreviewFile(null)
    setPreviewText(null)
    setPreviewTextLoading(false)
    setPreviewSaveMessage('')
  }

  const galleryCounts = useMemo(() => {
    const counts: Record<GalleryCategory | 'all', number> = {
      all: galleryFiles.length,
      image: 0,
      video: 0,
      document: 0,
      other: 0,
    }
    for (const file of galleryFiles) counts[file.category]++
    return counts
  }, [galleryFiles])

  const filteredGalleryFiles = useMemo(
    () =>
      galleryCategoryFilter === 'all'
        ? galleryFiles
        : galleryFiles.filter((file) => file.category === galleryCategoryFilter),
    [galleryFiles, galleryCategoryFilter],
  )

  const navigateToView = useCallback(
    (view: 'devices' | 'send' | 'receive' | 'transfers' | 'gallery' | 'settings') => {
      setActiveView(view)
      if (view === 'gallery') void loadGallery()
    },
    [loadGallery],
  )

  useEffect(() => {
    let cancelled = false
    const handleEvent = (event: NativeEvent) => {
      if (cancelled) return
      switch (event.kind) {
        case 'progress':
          upsertTransfer(event.progress)
          if (!event.progress.outgoing && event.progress.status === 'completed') {
            void loadGallery()
          }
          break
        case 'incoming_offer':
          setIncomingOffers((current) =>
            current.some((offer) => offer.incomingId === event.offer.incomingId)
              ? current
              : [...current, event.offer],
          )
          if (event.progress) upsertTransfer(event.progress)
          break
        case 'incoming_resolved':
          setIncomingOffers((current) =>
            current.filter((offer) => offer.incomingId !== event.offer.incomingId),
          )
          upsertTransfer(event.progress)
          if (!event.progress.outgoing && event.progress.status === 'completed') {
            void loadGallery()
          }
          break
        case 'pairing_request':
          if (event.pairing.outgoing) {
            setPairingOutgoing(event.pairing)
          } else {
            setPairingIncoming((current) =>
              current.some((item) => item.incomingId === event.pairing.incomingId)
                ? current
                : [...current, event.pairing],
            )
          }
          break
        case 'pairing_resolved':
          if (event.pairing.outgoing) {
            setPairingOutgoing(null)
          } else if (event.pairing.incomingId) {
            setPairingIncoming((current) =>
              current.filter((item) => item.incomingId !== event.pairing.incomingId),
            )
          }
          break
        case 'paired':
          setPairingOutgoing(null)
          setMessage(`Paired with "${event.peerName}".`)
          void refreshDevices()
          break
        case 'unpaired':
          void refreshDevices()
          break
        case 'devices_changed':
          void refreshDevices()
          break
      }
    }
    const handleRefresh = () => {
      void Promise.all([refreshDevices(), refreshTransfers(), refreshIncoming()])
    }
    const handleNavigate = (event: Event) => {
      const view = (event as CustomEvent<unknown>).detail
      if (
        view === 'receive' || view === 'transfers' || view === 'devices' || view === 'gallery'
      ) {
        navigateToView(view)
      }
    }
    const unsubscribe = subscribeNativeEvents(handleEvent)
    window.addEventListener('deunic:refresh', handleRefresh)
    window.addEventListener('deunic:navigate', handleNavigate)
    void (async () => {
      try {
        const info = await startSharing()
        if (!info.success) throw new Error('Native transfer listener did not start.')
        if (!cancelled) setDeviceInfo(info)
      } catch {
        if (!cancelled) setMessage('Could not connect to the native sharing service.')
      }
      await Promise.all([refreshDevices(), refreshTransfers(), refreshIncoming()])
    })()
    // Devices-changed events can be missed (e.g. delivered before this
    // listener subscribed), and heartbeat announcements intentionally do
    // not re-fire them. Polling the cheap list calls keeps the device and
    // transfer lists correct even when an event is dropped.
    const poll = window.setInterval(() => {
      if (document.hidden) return
      void refreshDevices()
      void refreshTransfers()
      void refreshIncoming()
    }, 3000)
    return () => {
      cancelled = true
      window.clearInterval(poll)
      unsubscribe()
      window.removeEventListener('deunic:refresh', handleRefresh)
      window.removeEventListener('deunic:navigate', handleNavigate)
    }
  }, [loadGallery, navigateToView, refreshDevices, refreshTransfers, refreshIncoming, upsertTransfer])

  const toggleDevice = useCallback((id: string) => {
    setSelectedDevices((current) =>
      current.includes(id) ? current.filter((value) => value !== id) : [...current, id],
    )
  }, [])

  const selectDevice = useCallback(
    (device: SharingDeviceInfo) => {
      setFocusedDeviceId(device.id)
      toggleDevice(device.id)
    },
    [toggleDevice],
  )

  async function pickFiles() {
    if (pickerBusy) return
    setPickerBusy(true)
    setMessage('')
    try {
      const picked = await pickNativeFiles()
      if (picked.length) {
        setSelectedItems((current) => {
          const known = new Set(current.map((item) => item.path))
          return [...current, ...picked.filter((item) => !known.has(item.path))]
        })
      }
      setActiveView('send')
    } catch (error) {
      setMessage(errorText(error))
    } finally {
      setPickerBusy(false)
    }
  }

  async function pickFolder() {
    if (pickerBusy) return
    setPickerBusy(true)
    setMessage('')
    try {
      const picked = await pickNativeFolder()
      if (picked.length) {
        setSelectedItems((current) => {
          const known = new Set(current.map((item) => item.path))
          return [...current, ...picked.filter((item) => !known.has(item.path))]
        })
      }
      setActiveView('send')
    } catch (error) {
      setMessage(errorText(error))
    } finally {
      setPickerBusy(false)
    }
  }

  function handleDrop(event: DragEvent<HTMLDivElement>) {
    event.preventDefault()
    setIsDragging(false)
    const files = Array.from(event.dataTransfer.files) as Array<File & { path?: string }>
    const withPaths = files.filter((file) => typeof file.path === 'string' && file.path.length > 0)
    if (withPaths.length) {
      setSelectedItems((current) => [
        ...current,
        ...withPaths.map((file) => ({
          path: file.path as string,
          name: file.name,
          size: file.size,
          kind: 'file' as const,
        })),
      ])
      return
    }
    setMessage("Drag and drop cannot provide file paths here. Use the 'Select files' button.")
  }

  async function sendSelected() {
    if (!selectedDevices.length || !selectedItems.length) {
      setMessage('Select at least one recipient and one file or folder.')
      return
    }
    setMessage('')
    try {
      const ids = await sendNativeFiles(
        selectedItems.map((item) => item.path),
        selectedDevices,
      )
      if (!ids.length) {
        setMessage('Could not start sending.')
        return
      }
      setSelectedItems([])
      setMessage('')
      setActiveView('transfers')
      await refreshTransfers()
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  const pairDevice = useCallback(async (device: SharingDeviceInfo) => {
    setMessage('')
    try {
      const started = await requestNativePairing(device.id)
      if (!started) setMessage('Could not start pairing.')
    } catch (error) {
      setMessage(errorText(error))
    }
  }, [])

  const unpairDevice = useCallback(
    async (device: SharingDeviceInfo) => {
      try {
        await unpairNativeDevice(device.id)
        setSelectedDevices((current) => current.filter((id) => id !== device.id))
        await refreshDevices()
      } catch (error) {
        setMessage(errorText(error))
      }
    },
    [refreshDevices],
  )

  async function respondOffer(incomingId: string, accept: boolean) {
    setIncomingOffers((current) => current.filter((offer) => offer.incomingId !== incomingId))
    try {
      await respondNativeIncoming(incomingId, accept)
    } catch (error) {
      setMessage(errorText(error))
      await refreshIncoming()
    }
  }

  async function respondPairing(incomingId: string, accept: boolean) {
    setPairingIncoming((current) => current.filter((item) => item.incomingId !== incomingId))
    try {
      await respondNativePairing(incomingId, accept)
      if (accept) await refreshDevices()
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  const cancelTransfer = useCallback(async (transferId: string) => {
    try {
      await cancelNativeTransfer(transferId)
    } catch (error) {
      setMessage(errorText(error))
    }
  }, [])

  const retryTransfer = useCallback(
    async (transferId: string) => {
      try {
        const ok = await retryNativeTransfer(transferId)
        if (!ok) setMessage('Could not start retry.')
        else await refreshTransfers()
      } catch (error) {
        setMessage(errorText(error))
      }
    },
    [refreshTransfers],
  )

  const dismissTransfer = useCallback(async (transferId: string) => {
    setTransfers((current) => current.filter((t) => t.transferId !== transferId))
    try {
      const ok = await dismissNativeTransfer(transferId)
      if (!ok) await refreshTransfers()
    } catch (error) {
      setMessage(errorText(error))
      await refreshTransfers()
    }
  }, [refreshTransfers])

  const clearFinishedTransfers = useCallback(async () => {
    const finished = new Set(
      transfers
        .filter((t) => ['completed', 'failed', 'cancelled'].includes(t.status))
        .map((t) => t.transferId),
    )
    if (!finished.size) return
    setTransfers((current) => current.filter((t) => !finished.has(t.transferId)))
    try {
      await clearFinishedNativeTransfers()
    } catch (error) {
      setMessage(errorText(error))
      await refreshTransfers()
    }
  }, [refreshTransfers, transfers])

  const filteredDevices = useMemo(
    () =>
      devices.filter((device) =>
        `${device.name} ${device.platform}`.toLowerCase().includes(search.toLowerCase()),
      ),
    [devices, search],
  )
  const focusedDevice = devices.find((device) => device.id === focusedDeviceId) ?? null
  const totalSelectedSize = selectedItems.reduce((total, item) => total + item.size, 0)
  const activeTransferCount = useMemo(
    () =>
      transfers.filter(
        (transfer) =>
          transfer.status === 'pending' ||
          transfer.status === 'waiting_approval' ||
          transfer.status === 'preparing' ||
          transfer.status === 'transferring',
      ).length,
    [transfers],
  )
  const activeTransfers = useMemo(
    () =>
      transfers.filter((transfer) =>
        ['pending', 'waiting_approval', 'preparing', 'transferring'].includes(transfer.status),
      ),
    [transfers],
  )
  const attentionTransfers = useMemo(
    () =>
      transfers.filter((transfer) =>
        ['failed', 'cancelled'].includes(transfer.status),
      ),
    [transfers],
  )
  const completedTransfers = useMemo(
    () =>
      transfers.filter((transfer) => transfer.status === 'completed'),
    [transfers],
  )
  const finishedCount = attentionTransfers.length + completedTransfers.length
  const attentionCount = incomingOffers.length + pairingIncoming.length

  return (
    <main className="sharing-shell">
      <header className="mobile-topbar">
        <button className="brand mobile-brand-button" onClick={() => setActiveView('devices')} type="button">
          <span className="brand-mark"><img className="brand-logo" src={logoGlyph} alt="" /></span><span>DeUnic</span>
        </button>
        <span className="mobile-status"><Wifi size={13} />{devices.length ? `${devices.length} nearby` : 'LAN'}</span>
        <button className="mobile-account-button" onClick={onOpenAccount} type="button" aria-label="Account settings">
          {accountEmail ? <span>{accountEmail.charAt(0).toUpperCase()}</span> : <User size={17} />}
        </button>
      </header>
      <aside className="sharing-sidebar">
        <button className="brand sharing-brand" onClick={() => setActiveView('devices')} type="button">
          <span className="brand-mark"><img className="brand-logo" src={logoGlyph} alt="" /></span><span>DeUnic</span>
        </button>
        <nav className="sharing-nav" aria-label="File sharing">
          <button className={activeView === 'devices' ? 'nav-item active' : 'nav-item'} onClick={() => setActiveView('devices')} type="button"><MonitorSmartphone size={18} /><span>Devices</span>{devices.length > 0 && <b>{devices.length}</b>}</button>
          <button className={activeView === 'send' ? 'nav-item active' : 'nav-item'} onClick={() => setActiveView('send')} type="button"><Send size={18} /><span>Send</span>{selectedItems.length > 0 && <b>{selectedItems.length}</b>}</button>
          <button className={activeView === 'receive' ? 'nav-item active' : 'nav-item'} onClick={() => setActiveView('receive')} type="button"><Upload size={18} /><span>Receive</span>{attentionCount > 0 && <b>{attentionCount}</b>}</button>
          <button className={activeView === 'transfers' ? 'nav-item active' : 'nav-item'} onClick={() => setActiveView('transfers')} type="button"><RefreshCw size={18} /><span>Transfers</span>{activeTransferCount > 0 && <b>{activeTransferCount}</b>}</button>
          {isAndroid && <button className={activeView === 'gallery' ? 'nav-item active' : 'nav-item'} onClick={() => navigateToView('gallery')} type="button"><Images size={18} /><span>Gallery</span></button>}
          <button className={activeView === 'settings' ? 'nav-item active' : 'nav-item'} onClick={() => setActiveView('settings')} type="button"><Settings size={18} /><span>Settings</span></button>
        </nav>
        <button className="profile-row" onClick={onOpenAccount} type="button" aria-label="Account settings">
          <span className="profile-avatar">{accountEmail ? accountEmail.charAt(0).toUpperCase() : <User size={16} />}</span><span><strong>{accountEmail || 'Guest'}</strong><small>{accountEmail ? 'Signed in · optional' : 'No account · sign in (optional)'}</small></span><ChevronRight size={16} />
        </button>
      </aside>

      <nav className={isAndroid ? 'mobile-bottom-nav has-gallery' : 'mobile-bottom-nav'} aria-label="File sharing">
        <button className={activeView === 'devices' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => setActiveView('devices')} type="button"><MonitorSmartphone size={19} /><span>Devices</span>{devices.length > 0 && <b>{devices.length}</b>}</button>
        <button className={activeView === 'send' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => setActiveView('send')} type="button"><Send size={19} /><span>Send</span>{selectedItems.length > 0 && <b>{selectedItems.length}</b>}</button>
        <button className={activeView === 'receive' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => setActiveView('receive')} type="button"><Upload size={19} /><span>Receive</span>{attentionCount > 0 && <b>{attentionCount}</b>}</button>
        <button className={activeView === 'transfers' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => setActiveView('transfers')} type="button"><RefreshCw size={19} /><span>Transfers</span>{activeTransferCount > 0 && <b>{activeTransferCount}</b>}</button>
        {isAndroid && <button className={activeView === 'gallery' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => navigateToView('gallery')} type="button"><Images size={19} /><span>Gallery</span></button>}
        <button className={activeView === 'settings' ? 'mobile-nav-item active' : 'mobile-nav-item'} onClick={() => setActiveView('settings')} type="button"><Settings size={19} /><span>Settings</span></button>
      </nav>

      <section className="sharing-content">
        {pairingOutgoing && (
          <div className="pairing-banner" role="status">
            <ShieldCheck size={20} />
            <div>
              <strong>Pairing code for "{pairingOutgoing.peerName}": <span className="code-display">{pairingOutgoing.code}</span></strong>
              <small>Only accept if the other device shows this same code.</small>
            </div>
          </div>
        )}
        {message && <p className="inline-message" role="status">{message}</p>}

        {activeView === 'devices' && (
          <div className="devices-layout">
            <div className="devices-main">
            <header className="sharing-header"><div><span className="eyebrow">LAN network</span><h1>Nearby devices</h1></div><button className="icon-button" onClick={() => void refreshDevices()} type="button" aria-label="Refresh"><RefreshCw size={17} /></button></header>
            <div className="search-row"><Search size={17} /><input value={search} onChange={(event) => setSearch(event.target.value)} placeholder="Search by device name" /></div>
            <div className="device-grid">
              {filteredDevices.map((device) => (
                <DeviceCard
                  device={device}
                  focused={device.id === focusedDeviceId}
                  key={device.id}
                  onPair={pairDevice}
                  onSelect={selectDevice}
                  onUnpair={unpairDevice}
                  selected={selectedDevices.includes(device.id)}
                />
              ))}
              {!filteredDevices.length && <div className="empty-state"><span><Wifi size={23} /></span><h2>No nearby devices</h2><p>Open DeUnic on another device on the same local network. It will appear here automatically.</p></div>}
            </div>
            <p className="devices-hint">Select a device to view its details. Any nearby device can send to you — nothing downloads until you accept the request on the Receive page.</p>
            </div>
            {focusedDevice && (
              <aside className="device-details" aria-label="Device details">
                <div className="details-head">
                  <span className="device-icon">{deviceIcon(focusedDevice.platform)}</span>
                  <div>
                    <h2>{focusedDevice.name}</h2>
                    <small>{focusedDevice.platform}</small>
                  </div>
                </div>
                <dl className="details-list">
                  <div><dt>Type</dt><dd>{deviceTypeLabel(focusedDevice.platform)}</dd></div>
                  <div><dt>Operating system</dt><dd>{focusedDevice.platform}</dd></div>
                  <div><dt>Status</dt><dd>Online</dd></div>
                  <div><dt>Connection</dt><dd>{focusedDevice.paired ? 'Trusted (paired)' : 'Not paired yet'}</dd></div>
                  <div><dt>Fingerprint</dt><dd><code>{focusedDevice.fingerprint}</code></dd></div>
                </dl>
                <div className="details-actions">
                  {focusedDevice.paired ? (
                    <button className="unpair-button details-button" onClick={() => void unpairDevice(focusedDevice)} type="button"><Unlock size={13} />Unpair</button>
                  ) : (
                    <button className="pair-button details-button" onClick={() => void pairDevice(focusedDevice)} type="button"><ShieldCheck size={13} />Pair</button>
                  )}
                  <button className={selectedDevices.includes(focusedDevice.id) ? 'recipient-toggle selected' : 'recipient-toggle'} onClick={() => toggleDevice(focusedDevice.id)} type="button">
                    {selectedDevices.includes(focusedDevice.id) ? <><Check size={14} />Selected as recipient</> : <><Plus size={14} />Select as recipient</>}
                  </button>
                </div>
              </aside>
            )}
          </div>
        )}

        {activeView === 'send' && (
          <>
            <header className="sharing-header"><div><span className="eyebrow">Send</span><h1>Select and send</h1></div></header>
            <div className={isDragging ? 'drop-zone dragging' : 'drop-zone'} onDragEnter={() => setIsDragging(true)} onDragLeave={() => setIsDragging(false)} onDragOver={(event) => event.preventDefault()} onDrop={handleDrop}>
              <span className="drop-icon"><Upload size={25} /></span><h2>Select files or folders</h2><p>Choose with the native file dialog</p>
              <div className="picker-row">
                <button className="picker-button" disabled={pickerBusy} onClick={() => void pickFiles()} type="button">Select files</button>
                <button className="picker-button secondary" disabled={pickerBusy} onClick={() => void pickFolder()} type="button">Select folder</button>
              </div>
            </div>
            {selectedItems.length > 0 && <div className="selected-panel"><div className="selected-head"><strong>{selectedItems.length} item(s)</strong><span>{formatBytes(totalSelectedSize)}</span></div>{selectedItems.map((item, index) => <div className="selected-item" key={`${item.path}-${index}`}><span className="item-icon">{item.kind === 'folder' ? <Folder size={18} /> : <Laptop size={18} />}</span><span><strong>{item.name}</strong><small>{formatBytes(item.size)} · {item.path}</small></span><button onClick={() => setSelectedItems((items) => items.filter((_, itemIndex) => itemIndex !== index))} type="button"><X size={16} /></button></div>)}</div>}
            <div className="recipient-row"><strong>Recipients</strong><span>{selectedDevices.length} selected</span></div>
            <div className="recipient-chips">{devices.map((device) => <button className={selectedDevices.includes(device.id) ? 'recipient-chip selected' : 'recipient-chip'} key={device.id} onClick={() => toggleDevice(device.id)} type="button">{device.paired ? '🔒 ' : ''}{device.name}</button>)}</div>
            <button className="send-button" disabled={!selectedItems.length || !selectedDevices.length} onClick={() => void sendSelected()} type="button"><Send size={17} />Send</button>
          </>
        )}

        {activeView === 'receive' && (
          <>
            <header className="sharing-header"><div><span className="eyebrow">Receive</span><h1>Incoming transfers</h1></div></header>
            {pairingIncoming.map((request) => (
              <article className="offer-card" key={request.incomingId}>
                <div className="offer-head">
                  <span className="item-icon"><ShieldCheck size={18} /></span>
                  <div><strong>Pairing request from "{request.peerName}"</strong><small>fingerprint {shortFingerprint(request.fingerprint)}</small></div>
                </div>
                <div className="pairing-code-row">
                  <span>Pairing code</span><span className="code-display big">{request.code}</span>
                  <small>Only accept if this matches the code shown on the other device.</small>
                </div>
                <div className="offer-actions">
                  <button className="accept-button" onClick={() => void respondPairing(request.incomingId, true)} type="button"><Check size={15} />Accept</button>
                  <button className="reject-button" onClick={() => void respondPairing(request.incomingId, false)} type="button"><Ban size={15} />Reject</button>
                </div>
              </article>
            ))}
            {incomingOffers.map((offer) => (
              <article className="offer-card" key={offer.incomingId}>
                <div className="offer-head">
                  <span className="item-icon"><ArrowDownToLine size={18} /></span>
                  <div><strong>Files from "{offer.senderName}"</strong><small>{offer.items.length} item(s) · {formatBytes(offer.totalBytes)} · fp {shortFingerprint(offer.fingerprint)}</small></div>
                </div>
                <ul className="offer-items">
                  {offer.items.slice(0, 20).map((item) => (
                    <li key={item.relativePath}>{item.directory ? '📁' : '📄'} {item.relativePath}{!item.directory && <span> · {formatBytes(item.size)}</span>}</li>
                  ))}
                  {offer.items.length > 20 && <li>…and {offer.items.length - 20} more</li>}
                </ul>
                <div className="offer-actions">
                  <button className="accept-button" onClick={() => void respondOffer(offer.incomingId, true)} type="button"><Check size={15} />Accept</button>
                  <button className="reject-button" onClick={() => void respondOffer(offer.incomingId, false)} type="button"><Ban size={15} />Reject</button>
                </div>
              </article>
            ))}
            {!incomingOffers.length && !pairingIncoming.length && (
              <div className="empty-state receive-empty"><span><Upload size={23} /></span><h2>No incoming requests</h2><p>Pairing and transfer requests will appear here. Transfers start only after you accept them.</p></div>
            )}
          </>
        )}

        {activeView === 'transfers' && (
          <>
            <header className="sharing-header">
              <div><span className="eyebrow">Transfer manager</span><h1>Transfers</h1></div>
              <div className="header-actions">
                <button className="mini-button" disabled={!finishedCount} onClick={() => void clearFinishedTransfers()} type="button"><Trash2 size={13} />Clear finished</button>
                <button className="icon-button" onClick={() => void refreshTransfers()} type="button" aria-label="Refresh"><RefreshCw size={17} /></button>
              </div>
            </header>
            {activeTransfers.length > 0 && <h2 className="section-heading">Active <span>{activeTransfers.length}</span></h2>}
            {activeTransfers.map((transfer) => (
              <TransferCard key={transfer.transferId} onCancel={cancelTransfer} onDismiss={dismissTransfer} onRetry={retryTransfer} transfer={transfer} />
            ))}
            {attentionTransfers.length > 0 && <h2 className="section-heading section-heading-alert">Needs attention <span>{attentionTransfers.length}</span></h2>}
            {attentionTransfers.map((transfer) => (
              <TransferCard key={transfer.transferId} onCancel={cancelTransfer} onDismiss={dismissTransfer} onRetry={retryTransfer} transfer={transfer} />
            ))}
            {completedTransfers.length > 0 && <h2 className="section-heading">Completed <span>{completedTransfers.length}</span></h2>}
            {completedTransfers.map((transfer) => (
              <TransferCard key={transfer.transferId} onCancel={cancelTransfer} onDismiss={dismissTransfer} onRetry={retryTransfer} transfer={transfer} />
            ))}
            {!transfers.length && <div className="empty-state receive-empty"><span><RefreshCw size={23} /></span><h2>No transfers yet</h2><p>Files you send or receive will appear here while they transfer. Completed and failed transfers can be cleared at any time.</p></div>}
          </>
        )}

        {activeView === 'gallery' && isAndroid && (
          <>
            <header className="sharing-header">
              <div><span className="eyebrow">Gallery</span><h1>Downloaded files</h1></div>
              <button className="mini-button" disabled={galleryLoading} onClick={() => void loadGallery()} type="button"><RefreshCw size={14} />{galleryLoading ? 'Loading…' : 'Refresh'}</button>
            </header>

            <div className="gallery-chips" aria-label="Filter by category">
              {GALLERY_CATEGORIES.map((category) => (
                <button
                  className={galleryCategoryFilter === category.id ? 'gallery-chip active' : 'gallery-chip'}
                  key={category.id}
                  onClick={() => setGalleryCategoryFilter(category.id)}
                  type="button"
                >
                  {category.label} <span>{galleryCounts[category.id]}</span>
                </button>
              ))}
            </div>

            {gallerySelected.length > 0 && (
              <div className="gallery-selectbar">
                <span>{gallerySelected.length} selected</span>
                <button className="mini-button" disabled={savingGallery} onClick={() => void saveSelectedToDevice(gallerySelected, false)} type="button"><Save size={14} />{savingGallery ? 'Saving…' : 'Save to device'}</button>
                <button className="mini-button cancel-button" disabled={deletingGallery} onClick={() => setConfirmingDelete([...gallerySelected])} type="button">Remove</button>
                <button className="mini-button" disabled={savingGallery} onClick={() => setGallerySelected([])} type="button">Clear</button>
              </div>
            )}

            {galleryError && (
              <div className="gallery-empty">
                <p>{galleryError}</p>
                <button className="mini-button" onClick={() => void loadGallery()} type="button"><RefreshCw size={14} />Retry</button>
              </div>
            )}

            {!galleryError && galleryFiles.length === 0 && !galleryLoading && (
              <div className="gallery-empty">
                <Folder size={28} />
                <strong>No downloaded files yet</strong>
                <p>Files you receive appear here. You can preview them and save copies to this device.</p>
              </div>
            )}

            {!galleryError && galleryFiles.length > 0 && filteredGalleryFiles.length === 0 && (
              <div className="gallery-empty"><p>No files in this category.</p></div>
            )}

            <div className="gallery-grid">
              {filteredGalleryFiles.map((file) => (
                <GalleryCard
                  file={file}
                  key={file.path}
                  onOpen={openGalleryPreview}
                  onToggle={toggleGallerySelected}
                  selected={gallerySelected.includes(file.path)}
                />
              ))}
            </div>
          </>
        )}

        {activeView === 'settings' && (
          <>
            <header className="sharing-header"><div><span className="eyebrow">Settings</span><h1>Settings</h1></div></header>

            <section className="settings-section">
              <h2>This device</h2>
              <div className="settings-card">
                <div className="settings-row"><span>Device name</span><strong>{deviceInfo?.deviceName || '—'}</strong></div>
                <div className="settings-row"><span>Platform</span><strong>{deviceInfo?.platform || '—'}</strong></div>
                <div className="settings-row"><span>Fingerprint</span><code>{deviceInfo?.fingerprint || '—'}</code></div>
                <div className="settings-row"><span>Receive folder</span><code>{deviceInfo?.receiveDir || '—'}</code></div>
                {deviceInfo && !isAndroid && (
                  <>
                    <button className="settings-button" disabled={receiveDirBusy} onClick={() => void chooseReceiveFolder()} type="button"><Folder size={16} />{receiveDirBusy ? 'Choosing…' : 'Choose download folder'}</button>
                    <p className="settings-note">Received files are saved to this folder. Choose any folder on this computer; your choice is remembered between restarts.</p>
                  </>
                )}
              </div>
            </section>

            <section className="settings-section">
              <h2>Network</h2>
              <div className="settings-card">
                <div className="settings-row"><span>Nearby devices</span><strong>{devices.length ? `${devices.length} found` : 'None found'}</strong></div>
                <p className="settings-note">Discovery is fully automatic while DeUnic is open: devices on the same Wi-Fi/LAN appear in the Devices list on their own, and disappear when they close. No IP address or network setup is ever needed — just open DeUnic on both devices.</p>
              </div>
            </section>

            <section className="settings-section">
              <h2>Paired devices</h2>
              <div className="settings-card">
                {devices.filter((device) => device.paired).length ? (
                  devices.filter((device) => device.paired).map((device) => (
                    <div className="settings-row" key={device.id}>
                      <span>{device.name}</span>
                      <button className="unpair-button" onClick={() => void unpairDevice(device)} type="button"><Unlock size={13} />Unpair</button>
                    </div>
                  ))
                ) : (
                  <p className="settings-note">No paired devices are currently nearby.</p>
                )}
              </div>
            </section>

            <section className="settings-section">
              <h2>Account</h2>
              <div className="settings-card">
                <div className="settings-row"><span>Status</span><strong>{accountEmail || 'Guest (no account)'}</strong></div>
                <p className="settings-note">An account is optional and is not required for file sharing. It will be used for future premium features.</p>
                <button className="settings-button" onClick={onOpenAccount} type="button">{accountEmail ? 'Manage account' : 'Sign in / Register'}</button>
              </div>
            </section>
          </>
        )}
      </section>
      {previewFile && (
        <div className="gallery-preview-overlay" role="dialog" aria-modal="true" aria-label={`Preview of ${previewFile.name}`}>
          <div className="gallery-preview-dialog">
            <div className="gallery-preview-head">
              <div>
                <strong title={previewFile.name}>{previewFile.name}</strong>
                <small>{formatBytes(previewFile.size)}{previewFile.modifiedMs ? ` · ${formatModified(previewFile.modifiedMs)}` : ''}</small>
              </div>
              <button className="gallery-close" onClick={closeGalleryPreview} type="button" aria-label="Close preview"><X size={18} /></button>
            </div>
            <div className="gallery-preview-body">
              {previewFile.category === 'image' && <img src={galleryPreviewUrl(previewFile.path)} alt={previewFile.name} />}
              {previewFile.category === 'video' && previewFile.size > 64 * 1024 * 1024 && (
                <div className="gallery-preview-note"><Film size={34} /><p>This video is too large to preview here. Save it to this device to watch it.</p></div>
              )}
              {previewFile.category === 'video' && previewFile.size <= 64 * 1024 * 1024 && (
                videoBlobUrl
                  ? <video src={videoBlobUrl} controls playsInline preload="auto" poster={previewFile.thumb ?? undefined} />
                  : <p className="gallery-preview-note">Loading video…</p>
              )}
              {previewFile.category === 'document' && isTextLikeFile(previewFile) && (
                previewTextLoading
                  ? <p className="gallery-preview-note">Loading preview…</p>
                  : <pre className="gallery-preview-text">{previewText?.text ?? ''}</pre>
              )}
              {previewFile.category === 'document' && previewFile.mime === 'application/pdf' && (
                <iframe src={galleryPreviewUrl(previewFile.path)} title={previewFile.name} />
              )}
              {previewFile.category === 'document' && !isTextLikeFile(previewFile) && previewFile.mime !== 'application/pdf' && (
                <div className="gallery-preview-note"><FileText size={34} /><p>No preview is available for this file type. Save it to this device to open it.</p></div>
              )}
              {previewFile.category === 'other' && (
                <div className="gallery-preview-note"><File size={34} /><p>No preview is available for this file type. Save it to this device to open it.</p></div>
              )}
            </div>
            {previewText?.truncated && <p className="settings-note">Preview truncated. Save the file to this device to see all of it.</p>}
            {previewSaveMessage && <p className="settings-note" role="status">{previewSaveMessage}</p>}
            <div className="gallery-preview-actions">
              <button className="mini-button" disabled={savingGallery} onClick={() => void saveSelectedToDevice([previewFile.path], true)} type="button"><Save size={14} />{savingGallery ? 'Saving…' : 'Save to device'}</button>
              <button className="mini-button cancel-button" disabled={deletingGallery} onClick={() => setConfirmingDelete([previewFile.path])} type="button">Remove</button>
              <button className="mini-button" onClick={closeGalleryPreview} type="button">Close</button>
            </div>
          </div>
        </div>
      )}
      {confirmingDelete && (
        <div className="gallery-preview-overlay" role="dialog" aria-modal="true" aria-label="Confirm permanent deletion">
          <div className="gallery-delete-dialog">
            <h2>Remove downloaded files?</h2>
            <p>{confirmingDelete.length} file(s) will be permanently deleted from DeUnic. This cannot be undone.</p>
            <div className="gallery-preview-actions">
              <button className="mini-button cancel-button" disabled={deletingGallery} onClick={() => setConfirmingDelete(null)} type="button">Cancel</button>
              <button className="mini-button danger-button" disabled={deletingGallery} onClick={() => void deleteSelectedFiles(confirmingDelete)} type="button">{deletingGallery ? 'Removing…' : 'Delete permanently'}</button>
            </div>
          </div>
        </div>
      )}
    </main>
  )
}

export default App
