import { Device } from '../entities'
import type { SharingStartInfo } from '../types'

export interface DeviceRepository {
  startSharing(): Promise<SharingStartInfo>
  listDevices(): Promise<Device[]>
  pairDevice(deviceId: string): Promise<boolean>
  unpairDevice(deviceId: string): Promise<boolean>
  setReceiveDir(path: string): Promise<{ success: boolean; receiveDir: string; error: string }>
}