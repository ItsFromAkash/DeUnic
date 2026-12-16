import { useCallback, useMemo } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { useDeviceRepository } from '@/presentation/context/hooks'
import { Device } from '@/domain/entities'

export function useDevices() {
  const { devices, selectedDevices, focusedDeviceId, search, deviceInfo } = useAppState()
  const dispatch = useAppDispatch()
  const deviceRepository = useDeviceRepository()

  const filteredDevices = useMemo(
    () =>
      devices.filter((device) =>
        `${device.name} ${device.platform}`.toLowerCase().includes(search.toLowerCase()),
      ),
    [devices, search],
  )

  const focusedDevice = devices.find((device) => device.id === focusedDeviceId) ?? null

  const toggleDevice = useCallback(
    (id: string) => {
      dispatch({ type: 'TOGGLE_DEVICE', payload: id })
    },
    [dispatch],
  )

  const selectDevice = useCallback(
    (device: Device) => {
      dispatch({ type: 'SET_FOCUSED_DEVICE_ID', payload: device.id })
      dispatch({ type: 'TOGGLE_DEVICE', payload: device.id })
    },
    [dispatch],
  )

  const pairDevice = useCallback(
    async (device: Device) => {
      dispatch({ type: 'SET_MESSAGE', payload: '' })
      try {
        const started = await deviceRepository.pairDevice(device.id)
        if (!started) dispatch({ type: 'SET_MESSAGE', payload: 'Could not start pairing.' })
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to pair' })
      }
    },
    [deviceRepository, dispatch],
  )

  const unpairDevice = useCallback(
    async (device: Device) => {
      try {
        await deviceRepository.unpairDevice(device.id)
        dispatch({ type: 'TOGGLE_DEVICE', payload: device.id })
        // Refresh will be triggered by event
      } catch (error) {
        dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to unpair' })
      }
    },
    [deviceRepository, dispatch],
  )

  const deviceTypeLabel = (platform: string): string => {
    return /android|iphone|ipad|ios|phone/i.test(platform) ? 'Mobile device' : 'Computer'
  }

  const deviceIcon = (platform: string): string => {
    return /android|iphone|ipad|ios|phone/i.test(platform) ? 'Smartphone' : 'Laptop'
  }

  const shortFingerprint = (fingerprint: string): string => {
    return fingerprint ? fingerprint.slice(0, 12) : 'unknown'
  }

  return {
    devices,
    filteredDevices,
    selectedDevices,
    focusedDeviceId,
    focusedDevice,
    search,
    setSearch: (value: string) => dispatch({ type: 'SET_SEARCH', payload: value }),
    toggleDevice,
    selectDevice,
    pairDevice,
    unpairDevice,
    deviceTypeLabel,
    deviceIcon,
    shortFingerprint,
    deviceInfo,
  }
}