import { useCallback } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { Device } from '@/domain/entities'

export function useSettings() {
  const { deviceInfo, devices, receiveDirBusy, accountEmail } = useAppState()
  const dispatch = useAppDispatch()

  const isAndroid = deviceInfo?.platform === 'Android'

  const chooseReceiveFolder = useCallback(async () => {
    if (receiveDirBusy) return
    dispatch({ type: 'SET_RECEIVE_DIR_BUSY', payload: true })
    try {
      // This would need a native call to pick a folder
      // For now, we'll use the existing setNativeReceiveDir
      // The actual implementation would need a folder picker
    } catch {
      dispatch({ type: 'SET_MESSAGE', payload: 'Could not change the download folder.' })
    } finally {
      dispatch({ type: 'SET_RECEIVE_DIR_BUSY', payload: false })
    }
  }, [receiveDirBusy, dispatch])

  const pairedDevices = devices.filter((d: Device) => d.paired)

  return {
    deviceInfo,
    isAndroid,
    receiveDirBusy,
    accountEmail,
    pairedDevices,
    chooseReceiveFolder,
  }
}