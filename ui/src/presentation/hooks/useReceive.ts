import { useCallback } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { usePairingRepository, useIncomingOfferRepository } from '@/presentation/context/hooks'

export function useReceive() {
  const { incomingOffers, pairingIncoming } = useAppState()
  const dispatch = useAppDispatch()
  const pairingRepository = usePairingRepository()
  const incomingOfferRepository = useIncomingOfferRepository()

  const respondOffer = useCallback(
    async (incomingId: string, accept: boolean) => {
      dispatch({ type: 'REMOVE_INCOMING_OFFER', payload: incomingId })
      try {
        await incomingOfferRepository.respondIncoming(incomingId, accept)
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to respond' })
      }
    },
    [dispatch, incomingOfferRepository],
  )

  const respondPairing = useCallback(
    async (incomingId: string, accept: boolean) => {
      dispatch({ type: 'REMOVE_PAIRING_INCOMING', payload: incomingId })
      try {
        await pairingRepository.respondPairing(incomingId, accept)
        if (accept) {
          // Refresh devices will be triggered by paired event
        }
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to respond' })
      }
    },
    [dispatch, pairingRepository],
  )

  const hasAttention = incomingOffers.length > 0 || pairingIncoming.length > 0

  return {
    incomingOffers,
    pairingIncoming,
    respondOffer,
    respondPairing,
    hasAttention,
  }
}