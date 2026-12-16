import type { DeviceRepository } from '@/domain/repositories'
import { Device } from '@/domain/entities'
import {
  startSharing,
  listDevices,
  requestNativePairing,
  unpairNativeDevice,
  setNativeReceiveDir,
  type SharingStartInfo,
  type SetReceiveDirResult,
} from '@/data/bridge/nativeBridge'

export class DeviceRepositoryImpl implements DeviceRepository {
  async startSharing(): Promise<SharingStartInfo> {
    return startSharing()
  }

  async listDevices(): Promise<Device[]> {
    const devices = await listDevices()
    return devices.map(Device.fromSharingDeviceInfo)
  }

  async pairDevice(deviceId: string): Promise<boolean> {
    return requestNativePairing(deviceId)
  }

  async unpairDevice(deviceId: string): Promise<boolean> {
    return unpairNativeDevice(deviceId)
  }

  async setReceiveDir(path: string): Promise<SetReceiveDirResult> {
    return setNativeReceiveDir(path)
  }
}