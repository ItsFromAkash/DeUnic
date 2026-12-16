import { IncomingOffer, PairingRequest } from '@/domain/entities'
import { Button, Icon } from '@/presentation/components/common'

interface ReceiveListProps {
  incomingOffers: IncomingOffer[]
  pairingIncoming: PairingRequest[]
  onAcceptOffer: (incomingId: string) => void
  onRejectOffer: (incomingId: string) => void
  onAcceptPairing: (incomingId: string) => void
  onRejectPairing: (incomingId: string) => void
}

export function ReceiveList({
  incomingOffers,
  pairingIncoming,
  onAcceptOffer,
  onRejectOffer,
  onAcceptPairing,
  onRejectPairing,
}: ReceiveListProps) {
  return (
    <div>
      <div className="mb-6">
        <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">Receive</span>
        <h1 className="text-3xl font-bold text-white mt-1">Incoming transfers</h1>
      </div>

      {pairingIncoming.map((request) => (
        <article key={request.incomingId} className="mb-4 p-4 border border-gray-800 rounded-xl bg-gray-900/50">
          <div className="flex items-start gap-3 mb-3">
            <span className="flex items-center justify-center flex-shrink-0 w-9 h-9 rounded-lg bg-purple-500/15 text-purple-500">
              <Icon name="ShieldCheck" size={18} />
            </span>
            <div className="min-w-0 flex-1">
              <strong className="block text-white">Pairing request from &quot;{request.peerName}&quot;</strong>
              <small className="text-gray-500">fingerprint {request.shortFingerprint}</small>
            </div>
          </div>
          <div className="flex items-center gap-4 flex-wrap mb-3">
            <span className="text-gray-500 text-sm">Pairing code</span>
            <span className="font-mono text-2xl font-bold text-white tracking-widest">{request.code}</span>
            <small className="text-gray-500 text-xs w-full">Only accept if this matches the code shown on the other device.</small>
          </div>
          <div className="flex flex-wrap gap-2">
            <Button
              variant="primary"
              leftIcon={<Icon name="Check" size={15} />}
              onClick={() => onAcceptPairing(request.incomingId)}
            >
              Accept
            </Button>
            <Button
              variant="ghost"
              leftIcon={<Icon name="Ban" size={15} />}
              onClick={() => onRejectPairing(request.incomingId)}
              className="text-red-400 hover:text-red-300"
            >
              Reject
            </Button>
          </div>
        </article>
      ))}

      {incomingOffers.map((offer) => (
        <article key={offer.incomingId} className="mb-4 p-4 border border-gray-800 rounded-xl bg-gray-900/50">
          <div className="flex items-start gap-3 mb-3">
            <span className="flex items-center justify-center flex-shrink-0 w-9 h-9 rounded-lg bg-blue-500/15 text-blue-500">
              <Icon name="ArrowDownToLine" size={18} />
            </span>
            <div className="min-w-0 flex-1">
              <strong className="block text-white">Files from &quot;{offer.senderName}&quot;</strong>
              <small className="text-gray-500">
                {offer.items.length} item(s) · {formatBytes(offer.totalBytes)} · fp {offer.fingerprint.slice(0, 12)}
              </small>
            </div>
          </div>
          <ul className="mb-3 max-h-48 overflow-auto p-3 bg-gray-900 border border-gray-800 rounded-lg text-sm text-gray-400 space-y-1">
            {offer.items.slice(0, 20).map((item) => (
              <li key={item.relativePath} className="flex items-center gap-2">
                {item.directory ? <Icon name="Folder" size={14} /> : <Icon name="File" size={14} />}
                <span className="truncate">{item.relativePath}</span>
                {!item.directory && <span className="text-gray-500">· {formatBytes(item.size)}</span>}
              </li>
            ))}
            {offer.items.length > 20 && <li>…and {offer.items.length - 20} more</li>}
          </ul>
          <div className="flex flex-wrap gap-2">
            <Button
              variant="primary"
              leftIcon={<Icon name="Check" size={15} />}
              onClick={() => onAcceptOffer(offer.incomingId)}
            >
              Accept
            </Button>
            <Button
              variant="ghost"
              leftIcon={<Icon name="Ban" size={15} />}
              onClick={() => onRejectOffer(offer.incomingId)}
              className="text-red-400 hover:text-red-300"
            >
              Reject
            </Button>
          </div>
        </article>
      ))}

      {!incomingOffers.length && !pairingIncoming.length && (
        <div className="flex flex-col items-center justify-center py-12 px-4 text-center border border-dashed border-gray-800 rounded-2xl bg-gray-900/30">
          <span className="flex items-center justify-center w-12 h-12 rounded-full bg-gray-800 text-gray-400 mb-3">
            <Icon name="Upload" size={23} />
          </span>
          <h2 className="text-lg font-semibold text-white mb-1">No incoming requests</h2>
          <p className="text-gray-500 max-w-md">
            Pairing and transfer requests will appear here. Transfers start only after you accept them.
          </p>
        </div>
      )}
    </div>
  )
}

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}