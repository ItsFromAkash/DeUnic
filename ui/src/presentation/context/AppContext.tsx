import { useReducer, type ReactNode, type Dispatch } from 'react'
import { AppContext } from './AppContextValue'
import { Device, GalleryFile, Transfer, PairingRequest, IncomingOffer, PickedItemEntity } from '@/domain/entities'
import type { ViewName, GalleryCategory } from '@/domain/types'
import {
  DeviceRepositoryImpl,
  TransferRepositoryImpl,
  GalleryRepositoryImpl,
  AccountRepositoryImpl,
  PairingRepositoryImpl,
  IncomingOfferRepositoryImpl,
  FilePickerRepositoryImpl,
} from '@/data/repositories'

export interface AppState {
  // Account
  accountEmail: string
  accountOpen: boolean

  // Views
  activeView: ViewName

  // Device info
  deviceInfo: {
    success: boolean
    deviceId: string
    deviceName: string
    platform: string
    fingerprint: string
    receiveDir: string
  } | null

  // Devices
  devices: Device[]
  selectedDevices: string[]
  focusedDeviceId: string
  search: string

  // Send
  selectedItems: PickedItemEntity[]
  pickerBusy: boolean
  isDragging: boolean

  // Transfers
  transfers: Transfer[]
  incomingOffers: IncomingOffer[]
  pairingIncoming: PairingRequest[]
  pairingOutgoing: PairingRequest | null
  receiveDirBusy: boolean

  // Gallery
  galleryFiles: GalleryFile[]
  galleryLoading: boolean
  galleryError: string
  galleryCategoryFilter: GalleryCategory | 'all'
  gallerySelected: string[]
  previewFile: GalleryFile | null
  previewText: { text: string; truncated: boolean } | null
  previewTextLoading: boolean
  previewSaveMessage: string
  videoBlobUrl: string | null
  savingGallery: boolean
  deletingGallery: boolean
  confirmingDelete: string[] | null

  // Message
  message: string
}

export type AppAction =
  | { type: 'SET_ACCOUNT_EMAIL'; payload: string }
  | { type: 'SET_ACCOUNT_OPEN'; payload: boolean }
  | { type: 'SET_ACTIVE_VIEW'; payload: ViewName }
  | { type: 'SET_DEVICE_INFO'; payload: AppState['deviceInfo'] }
  | { type: 'SET_DEVICES'; payload: Device[] }
  | { type: 'SET_SELECTED_DEVICES'; payload: string[] | ((current: string[], devices: Device[]) => string[]) }
  | { type: 'TOGGLE_DEVICE'; payload: string }
  | { type: 'SET_FOCUSED_DEVICE_ID'; payload: string }
  | { type: 'SET_SEARCH'; payload: string }
  | { type: 'SET_SELECTED_ITEMS'; payload: PickedItemEntity[] }
  | { type: 'ADD_SELECTED_ITEMS'; payload: PickedItemEntity[] }
  | { type: 'REMOVE_SELECTED_ITEM'; payload: number }
  | { type: 'CLEAR_SELECTED_ITEMS' }
  | { type: 'SET_PICKER_BUSY'; payload: boolean }
  | { type: 'SET_IS_DRAGGING'; payload: boolean }
  | { type: 'SET_TRANSFERS'; payload: Transfer[] }
  | { type: 'UPSERT_TRANSFER'; payload: Transfer }
  | { type: 'REMOVE_TRANSFER'; payload: string }
  | { type: 'SET_INCOMING_OFFERS'; payload: IncomingOffer[] }
  | { type: 'ADD_INCOMING_OFFER'; payload: IncomingOffer }
  | { type: 'REMOVE_INCOMING_OFFER'; payload: string }
  | { type: 'SET_PAIRING_INCOMING'; payload: PairingRequest[] }
  | { type: 'ADD_PAIRING_INCOMING'; payload: PairingRequest }
  | { type: 'REMOVE_PAIRING_INCOMING'; payload: string }
  | { type: 'SET_PAIRING_OUTGOING'; payload: PairingRequest | null }
  | { type: 'SET_RECEIVE_DIR_BUSY'; payload: boolean }
  | { type: 'SET_GALLERY_FILES'; payload: GalleryFile[] }
  | { type: 'SET_GALLERY_LOADING'; payload: boolean }
  | { type: 'SET_GALLERY_ERROR'; payload: string }
  | { type: 'SET_GALLERY_CATEGORY_FILTER'; payload: GalleryCategory | 'all' }
  | { type: 'SET_GALLERY_SELECTED'; payload: string[] }
  | { type: 'TOGGLE_GALLERY_SELECTED'; payload: string }
  | { type: 'SET_PREVIEW_FILE'; payload: GalleryFile | null }
  | { type: 'SET_PREVIEW_TEXT'; payload: { text: string; truncated: boolean } | null }
  | { type: 'SET_PREVIEW_TEXT_LOADING'; payload: boolean }
  | { type: 'SET_PREVIEW_SAVE_MESSAGE'; payload: string }
  | { type: 'SET_VIDEO_BLOB_URL'; payload: string | null }
  | { type: 'SET_SAVING_GALLERY'; payload: boolean }
  | { type: 'SET_DELETING_GALLERY'; payload: boolean }
  | { type: 'SET_CONFIRMING_DELETE'; payload: string[] | null }
  | { type: 'SET_MESSAGE'; payload: string }
  | { type: 'CLOSE_GALLERY_PREVIEW' }

const initialState: AppState = {
  accountEmail: '',
  accountOpen: false,
  activeView: 'devices',
  deviceInfo: null,
  devices: [],
  selectedDevices: [],
  focusedDeviceId: '',
  search: '',
  selectedItems: [],
  pickerBusy: false,
  isDragging: false,
  transfers: [],
  incomingOffers: [],
  pairingIncoming: [],
  pairingOutgoing: null,
  receiveDirBusy: false,
  galleryFiles: [],
  galleryLoading: false,
  galleryError: '',
  galleryCategoryFilter: 'all',
  gallerySelected: [],
  previewFile: null,
  previewText: null,
  previewTextLoading: false,
  previewSaveMessage: '',
  videoBlobUrl: null,
  savingGallery: false,
  deletingGallery: false,
  confirmingDelete: null,
  message: '',
}

function appReducer(state: AppState, action: AppAction): AppState {
  switch (action.type) {
    case 'SET_ACCOUNT_EMAIL':
      return { ...state, accountEmail: action.payload }
    case 'SET_ACCOUNT_OPEN':
      return { ...state, accountOpen: action.payload }
    case 'SET_ACTIVE_VIEW':
      return { ...state, activeView: action.payload }
    case 'SET_DEVICE_INFO':
      return { ...state, deviceInfo: action.payload }
    case 'SET_DEVICES':
      return { ...state, devices: action.payload }
    case 'SET_SELECTED_DEVICES':
      if (typeof action.payload === 'function') {
        return { ...state, selectedDevices: action.payload(state.selectedDevices, state.devices) }
      }
      return { ...state, selectedDevices: action.payload }
    case 'TOGGLE_DEVICE': {
      const id = action.payload
      const selected = state.selectedDevices.includes(id)
        ? state.selectedDevices.filter((d) => d !== id)
        : [...state.selectedDevices, id]
      return { ...state, selectedDevices: selected }
    }
    case 'SET_FOCUSED_DEVICE_ID':
      return { ...state, focusedDeviceId: action.payload }
    case 'SET_SEARCH':
      return { ...state, search: action.payload }
    case 'SET_SELECTED_ITEMS':
      return { ...state, selectedItems: action.payload }
    case 'ADD_SELECTED_ITEMS': {
      const known = new Set(state.selectedItems.map((item) => item.path))
      const newItems = action.payload.filter((item) => !known.has(item.path))
      return { ...state, selectedItems: [...state.selectedItems, ...newItems] }
    }
    case 'REMOVE_SELECTED_ITEM':
      return {
        ...state,
        selectedItems: state.selectedItems.filter((_, index) => index !== action.payload),
      }
    case 'CLEAR_SELECTED_ITEMS':
      return { ...state, selectedItems: [] }
    case 'SET_PICKER_BUSY':
      return { ...state, pickerBusy: action.payload }
    case 'SET_IS_DRAGGING':
      return { ...state, isDragging: action.payload }
    case 'SET_TRANSFERS':
      return { ...state, transfers: action.payload }
    case 'UPSERT_TRANSFER': {
      const index = state.transfers.findIndex((t) => t.transferId === action.payload.transferId)
      if (index === -1) {
        return { ...state, transfers: [action.payload, ...state.transfers] }
      }
      const next = [...state.transfers]
      next[index] = action.payload
      return { ...state, transfers: next }
    }
    case 'REMOVE_TRANSFER':
      return { ...state, transfers: state.transfers.filter((t) => t.transferId !== action.payload) }
    case 'SET_INCOMING_OFFERS':
      return { ...state, incomingOffers: action.payload }
    case 'ADD_INCOMING_OFFER': {
      if (state.incomingOffers.some((o) => o.incomingId === action.payload.incomingId)) {
        return state
      }
      return { ...state, incomingOffers: [...state.incomingOffers, action.payload] }
    }
    case 'REMOVE_INCOMING_OFFER':
      return {
        ...state,
        incomingOffers: state.incomingOffers.filter((o) => o.incomingId !== action.payload),
      }
    case 'SET_PAIRING_INCOMING':
      return { ...state, pairingIncoming: action.payload }
    case 'ADD_PAIRING_INCOMING': {
      if (state.pairingIncoming.some((p) => p.incomingId === action.payload.incomingId)) {
        return state
      }
      return { ...state, pairingIncoming: [...state.pairingIncoming, action.payload] }
    }
    case 'REMOVE_PAIRING_INCOMING':
      return {
        ...state,
        pairingIncoming: state.pairingIncoming.filter((p) => p.incomingId !== action.payload),
      }
    case 'SET_PAIRING_OUTGOING':
      return { ...state, pairingOutgoing: action.payload }
    case 'SET_RECEIVE_DIR_BUSY':
      return { ...state, receiveDirBusy: action.payload }
    case 'SET_GALLERY_FILES':
      return { ...state, galleryFiles: action.payload }
    case 'SET_GALLERY_LOADING':
      return { ...state, galleryLoading: action.payload }
    case 'SET_GALLERY_ERROR':
      return { ...state, galleryError: action.payload }
    case 'SET_GALLERY_CATEGORY_FILTER':
      return { ...state, galleryCategoryFilter: action.payload }
    case 'SET_GALLERY_SELECTED':
      return { ...state, gallerySelected: action.payload }
    case 'TOGGLE_GALLERY_SELECTED': {
      const path = action.payload
      const selected = state.gallerySelected.includes(path)
        ? state.gallerySelected.filter((p) => p !== path)
        : [...state.gallerySelected, path]
      return { ...state, gallerySelected: selected }
    }
    case 'SET_PREVIEW_FILE':
      return { ...state, previewFile: action.payload }
    case 'SET_PREVIEW_TEXT':
      return { ...state, previewText: action.payload }
    case 'SET_PREVIEW_TEXT_LOADING':
      return { ...state, previewTextLoading: action.payload }
    case 'SET_PREVIEW_SAVE_MESSAGE':
      return { ...state, previewSaveMessage: action.payload }
    case 'SET_VIDEO_BLOB_URL':
      return { ...state, videoBlobUrl: action.payload }
    case 'SET_SAVING_GALLERY':
      return { ...state, savingGallery: action.payload }
    case 'SET_DELETING_GALLERY':
      return { ...state, deletingGallery: action.payload }
    case 'SET_CONFIRMING_DELETE':
      return { ...state, confirmingDelete: action.payload }
    case 'SET_MESSAGE':
      return { ...state, message: action.payload }
    case 'CLOSE_GALLERY_PREVIEW':
      return {
        ...state,
        previewFile: null,
        previewText: null,
        previewTextLoading: false,
        previewSaveMessage: '',
        videoBlobUrl: null,
      }
    default:
      return state
  }
}

export interface AppContextValue {
  state: AppState
  dispatch: Dispatch<AppAction>
  deviceRepository: DeviceRepositoryImpl
  transferRepository: TransferRepositoryImpl
  galleryRepository: GalleryRepositoryImpl
  accountRepository: AccountRepositoryImpl
  pairingRepository: PairingRepositoryImpl
  incomingOfferRepository: IncomingOfferRepositoryImpl
  filePickerRepository: FilePickerRepositoryImpl
}

export function AppProvider({ children }: { children: ReactNode }) {
  const [state, dispatch] = useReducer(appReducer, initialState)

  const deviceRepository = new DeviceRepositoryImpl()
  const transferRepository = new TransferRepositoryImpl()
  const galleryRepository = new GalleryRepositoryImpl()
  const accountRepository = new AccountRepositoryImpl()
  const pairingRepository = new PairingRepositoryImpl()
  const incomingOfferRepository = new IncomingOfferRepositoryImpl()
  const filePickerRepository = new FilePickerRepositoryImpl()

  const value: AppContextValue = {
    state,
    dispatch,
    deviceRepository,
    transferRepository,
    galleryRepository,
    accountRepository,
    pairingRepository,
    incomingOfferRepository,
    filePickerRepository,
  }

  return <AppContext.Provider value={value}>{children}</AppContext.Provider>
}
