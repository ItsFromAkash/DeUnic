import { memo } from 'react'
import { Transfer } from '@/domain/entities'
import { Button, Icon, type IconName } from '@/presentation/components/common'

interface TransferCardProps {
  transfer: Transfer
  onCancel: (transferId: string) => void
  onDismiss: (transferId: string) => void
  onRetry: (transferId: string) => void
}

const statusIconMap: Record<string, IconName> = {
  completed: 'CheckCircle2',
  failed: 'AlertTriangle',
  cancelled: 'Ban',
}

export const TransferCard = memo(function TransferCard({
  transfer,
  onCancel,
  onDismiss,
  onRetry,
}: TransferCardProps) {
  const isActive = transfer.isActive
  const isTerminal = transfer.isTerminal
  const isFailed = transfer.isFailed
  const isRetryable = transfer.isRetryable

  const statusIconName = statusIconMap[transfer.status] || (transfer.outgoing ? 'ArrowUpFromLine' : 'ArrowDownToLine')
  const statusColors = {
    completed: 'border-green-500/30 bg-green-500/10',
    failed: 'border-red-500/35 bg-red-500/10',
    cancelled: 'opacity-80',
    default: 'border-gray-800 bg-gray-900/50',
  }

  const cardClass = isTerminal
    ? statusColors[transfer.status as keyof typeof statusColors] || statusColors.default
    : statusColors.default

  return (
    <article
      className={`
        rounded-2xl border p-4 transition-all duration-150
        ${cardClass}
        ${isActive ? 'shadow-xl' : ''}
      `}
    >
      <div className="flex items-start gap-3">
        <span className={`
          flex items-center justify-center flex-shrink-0 w-9 h-9 rounded-lg
          ${
            transfer.status === 'completed'
              ? 'bg-green-500/15 text-green-500'
              : transfer.status === 'failed'
              ? 'bg-red-500/15 text-red-500'
              : transfer.status === 'cancelled'
              ? 'bg-gray-800 text-gray-500'
              : transfer.outgoing
              ? 'bg-blue-500/15 text-blue-500'
              : 'bg-purple-500/15 text-purple-500'
          }
        `}>
          <Icon name={statusIconName} size={18} />
        </span>
        <div className="flex-1 min-w-0">
          <strong className="block text-white truncate">
            {transfer.currentItem || transfer.peerName}
          </strong>
          <small className="text-gray-500 block truncate">
            {transfer.outgoing ? 'Sending to' : 'Receiving from'} {transfer.peerName} ·{' '}
            {transfer.transferredBytes > 0 ? formatBytes(transfer.transferredBytes) : '0 B'} /{' '}
            {transfer.totalBytes > 0 ? formatBytes(transfer.totalBytes) : '—'}
          </small>
        </div>
        {isTerminal && (
          <button
            onClick={() => onDismiss(transfer.transferId)}
            className="flex items-center justify-center flex-shrink-0 w-8 h-8 rounded-lg hover:bg-white/5 text-gray-500 transition-colors"
            aria-label={`Dismiss ${transfer.currentItem || transfer.peerName}`}
            type="button"
          >
            <Icon name="X" size={15} />
          </button>
        )}
      </div>

      {isActive ? (
        <>
          <div className="mt-3 h-1.5 rounded-full bg-gray-800 overflow-hidden">
            <span
              className="block h-full bg-white transition-transform duration-300 ease-linear"
              style={{ transform: `scaleX(${transfer.percent / 100})`, transformOrigin: 'left center' }}
            />
          </div>
          <div className="mt-2 flex flex-wrap items-center justify-between gap-2 text-xs text-gray-500">
            <span>
              {transfer.statusLabel}{transfer.currentItem ? ` · ${transfer.currentItem}` : ''}
            </span>
            <span>
              {transfer.percent}%{transfer.bytesPerSecond > 0 ? ` · ${formatBytes(transfer.bytesPerSecond)}/s` : ''}
              {transfer.etaSeconds >= 0 ? ` · ${transfer.formattedEta}` : ''}
            </span>
          </div>
        </>
      ) : (
        <div className="mt-2 flex flex-wrap items-center gap-2">
          <span
            className={`
              inline-flex items-center px-2.5 py-0.5 rounded-full text-xs font-semibold
              ${
                transfer.status === 'completed'
                  ? 'bg-green-500/15 text-green-500'
                  : transfer.status === 'failed'
                  ? 'bg-red-500/15 text-red-500'
                  : 'bg-gray-800 text-gray-300'
              }
            `}
          >
            {transfer.statusLabel}
          </span>
          <span className="text-xs text-gray-500">
            {transfer.status === 'completed'
              ? 'All files transferred'
              : `${formatBytes(transfer.transferredBytes)} / ${formatBytes(transfer.totalBytes)}`}
          </span>
        </div>
      )}

      {isFailed && (
        <p className="mt-3 text-sm text-red-400 bg-red-500/10 rounded-xl p-3" role="status">
          {transfer.error || (transfer.status === 'failed' ? 'Transfer failed.' : 'Transfer cancelled.')}
        </p>
      )}

      {(isActive || isRetryable) && (
        <div className="mt-3 flex flex-wrap gap-2">
          {isActive && (
            <Button
              variant="mini"
              size="sm"
              leftIcon={<Icon name="Ban" size={13} />}
              onClick={() => onCancel(transfer.transferId)}
              className="text-red-400 hover:text-red-300 border-red-500/40 hover:border-red-500"
            >
              Cancel
            </Button>
          )}
          {isRetryable && (
            <Button
              variant="primary"
              size="sm"
              leftIcon={<Icon name="RotateCcw" size={13} />}
              onClick={() => onRetry(transfer.transferId)}
            >
              Retry
            </Button>
          )}
        </div>
      )}
    </article>
  )
})

TransferCard.displayName = 'TransferCard'

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}