import { useCallback, useMemo } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { useTransferRepository } from '@/presentation/context/hooks'
import { Transfer } from '@/domain/entities'

export function useTransfers() {
  const { transfers } = useAppState()
  const dispatch = useAppDispatch()
  const transferRepository = useTransferRepository()

  const activeTransfers = useMemo(
    () => transfers.filter((t: Transfer) => t.isActive),
    [transfers],
  )
  const attentionTransfers = useMemo(
    () => transfers.filter((t: Transfer) => ['failed', 'cancelled'].includes(t.status)),
    [transfers],
  )
  const completedTransfers = useMemo(
    () => transfers.filter((t: Transfer) => t.status === 'completed'),
    [transfers],
  )
  const activeTransferCount = activeTransfers.length
  const attentionCount = attentionTransfers.length
  const finishedCount = attentionTransfers.length + completedTransfers.length

  const cancelTransfer = useCallback(
    async (transferId: string) => {
      try {
        await transferRepository.cancelTransfer(transferId)
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to cancel' })
      }
    },
    [transferRepository, dispatch],
  )

  const retryTransfer = useCallback(
    async (transferId: string) => {
      try {
        const ok = await transferRepository.retryTransfer(transferId)
        if (!ok) {
          dispatch({ type: 'SET_MESSAGE', payload: 'Could not start retry.' })
        }
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to retry' })
      }
    },
    [transferRepository, dispatch],
  )

  const dismissTransfer = useCallback(
    async (transferId: string) => {
      dispatch({ type: 'REMOVE_TRANSFER', payload: transferId })
      try {
        const ok = await transferRepository.dismissTransfer(transferId)
        if (!ok) {
          // Refresh would be triggered by event
        }
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to dismiss' })
      }
    },
    [transferRepository, dispatch],
  )

  const clearFinishedTransfers = useCallback(async () => {
    const finished = new Set(
      transfers
        .filter((t: Transfer) => ['completed', 'failed', 'cancelled'].includes(t.status))
        .map((t: Transfer) => t.transferId),
    )
    if (!finished.size) return
    dispatch({ type: 'SET_TRANSFERS', payload: transfers.filter((t: Transfer) => !finished.has(t.transferId)) })
    try {
      await transferRepository.clearFinishedTransfers()
    } catch (error) {
      dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to clear' })
    }
  }, [transfers, transferRepository, dispatch])

  return {
    transfers,
    activeTransfers,
    attentionTransfers,
    completedTransfers,
    activeTransferCount,
    attentionCount,
    finishedCount,
    cancelTransfer,
    retryTransfer,
    dismissTransfer,
    clearFinishedTransfers,
  }
}