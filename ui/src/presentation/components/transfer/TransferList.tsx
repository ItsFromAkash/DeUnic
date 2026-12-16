import { Transfer } from '@/domain/entities'
import { TransferCard } from './TransferCard'
import { Button, Icon } from '@/presentation/components/common'

interface TransferListProps {
  transfers: Transfer[]
  activeTransfers: Transfer[]
  attentionTransfers: Transfer[]
  completedTransfers: Transfer[]
  activeTransferCount: number
  finishedCount: number
  onCancel: (transferId: string) => void
  onDismiss: (transferId: string) => void
  onRetry: (transferId: string) => void
  onClearFinished: () => void
  onRefresh: () => void
}

export function TransferList({
  transfers,
  activeTransfers,
  attentionTransfers,
  completedTransfers,
  activeTransferCount,
  finishedCount,
  onCancel,
  onDismiss,
  onRetry,
  onClearFinished,
  onRefresh,
}: TransferListProps) {
  return (
    <div>
      <div className="flex items-center justify-between gap-4 mb-6">
        <div>
          <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">Transfer manager</span>
          <h1 className="text-3xl font-bold text-white mt-1">Transfers</h1>
        </div>
        <div className="flex items-center gap-2">
          {finishedCount > 0 && (
            <Button
              variant="mini"
              size="sm"
              leftIcon={<Icon name="Trash2" size={13} />}
              onClick={onClearFinished}
            >
              Clear finished
            </Button>
          )}
          <Button variant="ghost" size="sm" leftIcon={<Icon name="RefreshCw" size={17} />} onClick={onRefresh} aria-label="Refresh" />
        </div>
      </div>

      {activeTransfers.length > 0 && (
        <>
          <h2 className="flex items-center gap-2 text-lg font-semibold text-white mb-4">
            Active <span className="px-2 py-0.5 text-xs font-bold bg-gray-800 text-gray-400 rounded-full">{activeTransferCount}</span>
          </h2>
          <div className="space-y-3 mb-6">
            {activeTransfers.map((transfer) => (
              <TransferCard
                key={transfer.transferId}
                transfer={transfer}
                onCancel={onCancel}
                onDismiss={onDismiss}
                onRetry={onRetry}
              />
            ))}
          </div>
        </>
      )}

      {attentionTransfers.length > 0 && (
        <>
          <h2 className="flex items-center gap-2 text-lg font-semibold text-red-400 mb-4">
            Needs attention <span className="px-2 py-0.5 text-xs font-bold bg-red-500/15 text-red-400 rounded-full">{attentionTransfers.length}</span>
          </h2>
          <div className="space-y-3 mb-6">
            {attentionTransfers.map((transfer) => (
              <TransferCard
                key={transfer.transferId}
                transfer={transfer}
                onCancel={onCancel}
                onDismiss={onDismiss}
                onRetry={onRetry}
              />
            ))}
          </div>
        </>
      )}

      {completedTransfers.length > 0 && (
        <>
          <h2 className="flex items-center gap-2 text-lg font-semibold text-white mb-4">
            Completed <span className="px-2 py-0.5 text-xs font-bold bg-gray-800 text-gray-400 rounded-full">{completedTransfers.length}</span>
          </h2>
          <div className="space-y-3 mb-6">
            {completedTransfers.map((transfer) => (
              <TransferCard
                key={transfer.transferId}
                transfer={transfer}
                onCancel={onCancel}
                onDismiss={onDismiss}
                onRetry={onRetry}
              />
            ))}
          </div>
        </>
      )}

      {!transfers.length && (
        <div className="flex flex-col items-center justify-center py-12 px-4 text-center border border-dashed border-gray-800 rounded-2xl bg-gray-900/30">
          <span className="flex items-center justify-center w-12 h-12 rounded-full bg-gray-800 text-gray-400 mb-3">
            <Icon name="RefreshCw" size={23} />
          </span>
          <h2 className="text-lg font-semibold text-white mb-1">No transfers yet</h2>
          <p className="text-gray-500 max-w-md">
            Files you send or receive will appear here while they transfer. Completed and failed transfers can be cleared at any time.
          </p>
        </div>
      )}
    </div>
  )
}