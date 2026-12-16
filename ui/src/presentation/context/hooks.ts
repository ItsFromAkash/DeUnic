import { useContext } from 'react'
import { AppContext } from './AppContextValue'
import type { AppContextValue, AppState, AppAction } from './AppContext'

export function useAppContext(): AppContextValue {
  const context = useContext(AppContext)
  if (!context) {
    throw new Error('useAppContext must be used within an AppProvider')
  }
  return context
}

export function useAppState(): AppState {
  return useAppContext().state
}

export function useAppDispatch(): React.Dispatch<AppAction> {
  return useAppContext().dispatch
}

export function useDeviceRepository() {
  return useAppContext().deviceRepository
}

export function useTransferRepository() {
  return useAppContext().transferRepository
}

export function useGalleryRepository() {
  return useAppContext().galleryRepository
}

export function useAccountRepository() {
  return useAppContext().accountRepository
}

export function usePairingRepository() {
  return useAppContext().pairingRepository
}

export function useIncomingOfferRepository() {
  return useAppContext().incomingOfferRepository
}

export function useFilePickerRepository() {
  return useAppContext().filePickerRepository
}
