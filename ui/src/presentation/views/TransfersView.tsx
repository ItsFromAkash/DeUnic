import { useTransfers } from '@/presentation/hooks'
import { TransferList } from '@/presentation/components/transfer'
import { ContentArea } from '@/presentation/components/layout'

export function TransfersView() {
  const {
    transfers,
    activeTransfers,
    attentionTransfers,
    completedTransfers,
    activeTransferCount,
    finishedCount,
    cancelTransfer,
    retryTransfer,
    dismissTransfer,
    clearFinishedTransfers,
  } = useTransfers()

  return (
    <ContentArea>
      <TransferList
        transfers={transfers}
        activeTransfers={activeTransfers}
        attentionTransfers={attentionTransfers}
        completedTransfers={completedTransfers}
        activeTransferCount={activeTransferCount}
        finishedCount={finishedCount}
        onCancel={cancelTransfer}
        onDismiss={dismissTransfer}
        onRetry={retryTransfer}
        onClearFinished={clearFinishedTransfers}
        onRefresh={() => {}} // Refresh is handled by events
      />
    </ContentArea>
  )
}