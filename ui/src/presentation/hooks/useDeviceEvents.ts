import { useCallback, useEffect } from 'react'
import { useAppDispatch } from '@/presentation/context/hooks'
import type { NativeEvent, TransferProgressInfo, ViewName } from '@/domain/types'
import { Transfer, IncomingOffer, PairingRequest, Device } from '@/domain/entities'
import { useDeviceRepository, useTransferRepository, useGalleryRepository } from '@/presentation/context/hooks'
import { subscribeNativeEvents } from '@/data/bridge/nativeBridge'

export function useDeviceEvents() {
  const dispatch = useAppDispatch()
  const deviceRepository = useDeviceRepository()
  const transferRepository = useTransferRepository()
  const galleryRepository = useGalleryRepository()

  const refreshDevices = useCallback(async () => {
    try {
      const devices = await deviceRepository.listDevices()
      dispatch({ type: 'SET_DEVICES', payload: devices })
      dispatch({
        type: 'SET_SELECTED_DEVICES',
        payload: (current: string[], devices: Device[]) => {
          const available = new Set(devices.map((d) => d.id))
          return current.filter((id) => available.has(id))
        },
      })
    } catch {
      dispatch({ type: 'SET_DEVICES', payload: [] })
    }
  }, [deviceRepository, dispatch])

  const refreshTransfers = useCallback(async () => {
    try {
      const transfers = await transferRepository.listTransfers()
      dispatch({ type: 'SET_TRANSFERS', payload: transfers })
    } catch {
      // Keep last known state; event stream will update it.
    }
  }, [transferRepository, dispatch])

  const loadGallery = useCallback(async () => {
    dispatch({ type: 'SET_GALLERY_LOADING', payload: true })
    try {
      const files = await galleryRepository.listFiles()
      dispatch({ type: 'SET_GALLERY_FILES', payload: files })
      dispatch({ type: 'SET_GALLERY_ERROR', payload: '' })
    } catch {
      dispatch({ type: 'SET_GALLERY_ERROR', payload: 'Could not load downloaded files.' })
    } finally {
      dispatch({ type: 'SET_GALLERY_LOADING', payload: false })
    }
  }, [galleryRepository, dispatch])

  const upsertTransfer = useCallback(
    (progress: TransferProgressInfo) => {
      const transfer = Transfer.fromTransferProgressInfo(progress)
      dispatch({ type: 'UPSERT_TRANSFER', payload: transfer })
      if (!progress.outgoing && progress.status === 'completed') {
        loadGallery()
      }
    },
    [dispatch, loadGallery],
  )

  const handleEvent = useCallback(
    (event: NativeEvent) => {
      switch (event.kind) {
        case 'progress':
          upsertTransfer(event.progress)
          break
        case 'incoming_offer': {
          const offer = IncomingOffer.fromIncomingOfferInfo(event.offer)
          dispatch({ type: 'ADD_INCOMING_OFFER', payload: offer })
          if (event.progress) upsertTransfer(event.progress)
          break
        }
        case 'incoming_resolved': {
          dispatch({ type: 'REMOVE_INCOMING_OFFER', payload: event.offer.incomingId })
          upsertTransfer(event.progress)
          if (!event.progress.outgoing && event.progress.status === 'completed') {
            loadGallery()
          }
          break
        }
        case 'pairing_request': {
          const pairing = PairingRequest.fromPairingRequestInfo(event.pairing)
          if (event.pairing.outgoing) {
            dispatch({ type: 'SET_PAIRING_OUTGOING', payload: pairing })
          } else {
            dispatch({ type: 'ADD_PAIRING_INCOMING', payload: pairing })
          }
          break
        }
        case 'pairing_resolved': {
          if (event.pairing.outgoing) {
            dispatch({ type: 'SET_PAIRING_OUTGOING', payload: null })
          } else if (event.pairing.incomingId) {
            dispatch({ type: 'REMOVE_PAIRING_INCOMING', payload: event.pairing.incomingId })
          }
          break
        }
        case 'paired': {
          dispatch({ type: 'SET_PAIRING_OUTGOING', payload: null })
          dispatch({ type: 'SET_MESSAGE', payload: `Paired with "${event.peerName}".` })
          refreshDevices()
          break
        }
        case 'unpaired': {
          refreshDevices()
          break
        }
        case 'devices_changed': {
          refreshDevices()
          break
        }
      }
    },
    [dispatch, upsertTransfer, loadGallery, refreshDevices],
  )

  useEffect(() => {
    const unsubscribe = subscribeNativeEvents(handleEvent)
    const handleRefresh = () => {
      Promise.all([refreshDevices(), refreshTransfers(), loadGallery()])
    }
    const handleNavigate = (event: Event) => {
      const view = (event as CustomEvent<unknown>).detail
      if (
        view === 'receive' ||
        view === 'transfers' ||
        view === 'devices' ||
        view === 'gallery'
      ) {
        dispatch({ type: 'SET_ACTIVE_VIEW', payload: view as ViewName })
      }
    }
    window.addEventListener('deunic:refresh', handleRefresh)
    window.addEventListener('deunic:navigate', handleNavigate)

    // Initial load
    const init = async () => {
      try {
        const info = await deviceRepository.startSharing()
        if (!info.success) throw new Error('Native transfer listener did not start.')
        dispatch({ type: 'SET_DEVICE_INFO', payload: info })
      } catch {
        dispatch({ type: 'SET_MESSAGE', payload: 'Could not connect to the native sharing service.' })
      }
      await Promise.all([refreshDevices(), refreshTransfers(), loadGallery()])
    }
    init()

    // Polling for missed events
    const poll = window.setInterval(() => {
      if (document.hidden) return
      refreshDevices()
      refreshTransfers()
    }, 3000)

    return () => {
      window.clearInterval(poll)
      unsubscribe()
      window.removeEventListener('deunic:refresh', handleRefresh)
      window.removeEventListener('deunic:navigate', handleNavigate)
    }
  }, [
    handleEvent,
    refreshDevices,
    refreshTransfers,
    loadGallery,
    dispatch,
    deviceRepository,
  ])

  return { refreshDevices, refreshTransfers, loadGallery }
}