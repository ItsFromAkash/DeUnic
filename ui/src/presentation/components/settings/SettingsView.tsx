import { Device } from '@/domain/entities'
import { Button, Icon, Card } from '@/presentation/components/common'

interface DeviceInfo {
  success: boolean
  deviceId: string
  deviceName: string
  platform: string
  fingerprint: string
  receiveDir: string
}

interface SettingsViewProps {
  deviceInfo: DeviceInfo | null
  isAndroid: boolean
  receiveDirBusy: boolean
  accountEmail: string
  pairedDevices: Device[]
  onChooseReceiveFolder: () => void
  onUnpairDevice: (device: Device) => void
  onOpenAccount: () => void
}

export function SettingsView({
  deviceInfo,
  isAndroid,
  receiveDirBusy,
  accountEmail,
  pairedDevices,
  onChooseReceiveFolder,
  onUnpairDevice,
  onOpenAccount,
}: SettingsViewProps) {
  return (
    <div className="space-y-8">
      <div>
        <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">Settings</span>
        <h1 className="text-3xl font-bold text-white mt-1">Settings</h1>
      </div>

      <section className="space-y-4">
        <h2 className="text-base font-semibold text-white">This device</h2>
        <Card variant="outlined" padding="md">
          <div className="space-y-3">
            <div className="flex justify-between items-center py-2 border-b border-gray-800">
              <span className="text-gray-500">Device name</span>
              <strong className="text-white text-right truncate max-w-[200px]">{deviceInfo?.deviceName || '—'}</strong>
            </div>
            <div className="flex justify-between items-center py-2 border-b border-gray-800">
              <span className="text-gray-500">Platform</span>
              <strong className="text-white text-right truncate max-w-[200px]">{deviceInfo?.platform || '—'}</strong>
            </div>
            <div className="flex justify-between items-center py-2 border-b border-gray-800">
              <span className="text-gray-500">Fingerprint</span>
              <code className="text-gray-300 text-xs text-right truncate max-w-[200px] font-mono">{deviceInfo?.fingerprint || '—'}</code>
            </div>
            <div className="flex justify-between items-center py-2 border-b border-gray-800">
              <span className="text-gray-500">Receive folder</span>
              <code className="text-gray-300 text-xs text-right truncate max-w-[200px] font-mono">{deviceInfo?.receiveDir || '—'}</code>
            </div>
            {!isAndroid && deviceInfo && (
              <>
                <Button
                  variant="secondary"
                  leftIcon={<Icon name="Folder" size={16} />}
                  onClick={onChooseReceiveFolder}
                  disabled={receiveDirBusy}
                  className="w-full justify-center"
                >
                  {receiveDirBusy ? 'Choosing…' : 'Choose download folder'}
                </Button>
                <p className="text-sm text-gray-500 text-center">
                  Received files are saved to this folder. Choose any folder on this computer; your choice is remembered between restarts.
                </p>
              </>
            )}
          </div>
        </Card>
      </section>

      <section className="space-y-4">
        <h2 className="text-base font-semibold text-white">Network</h2>
        <Card variant="outlined" padding="md">
          <div className="flex justify-between items-center py-2">
            <span className="text-gray-500">Nearby devices</span>
            <strong className="text-white">Discovery is automatic</strong>
          </div>
          <p className="text-sm text-gray-500 pt-2">
            Discovery is fully automatic while DeUnic is open: devices on the same Wi-Fi/LAN appear in the Devices list on their own, and disappear when they close. No IP address or network setup is ever needed — just open DeUnic on both devices.
          </p>
        </Card>
      </section>

      <section className="space-y-4">
        <h2 className="text-base font-semibold text-white">Paired devices</h2>
        <Card variant="outlined" padding="md">
          {pairedDevices.length > 0 ? (
            <div className="space-y-2">
              {pairedDevices.map((device) => (
                <div key={device.id} className="flex justify-between items-center py-2 border-b border-gray-800 last:border-0">
                  <span className="text-white truncate max-w-[200px]">{device.name}</span>
                  <Button
                    variant="ghost"
                    size="sm"
                    leftIcon={<Icon name="Unlock" size={13} />}
                    onClick={() => onUnpairDevice(device)}
                  >
                    Unpair
                  </Button>
                </div>
              ))}
            </div>
          ) : (
            <p className="text-sm text-gray-500 text-center py-4">No paired devices are currently nearby.</p>
          )}
        </Card>
      </section>

      <section className="space-y-4">
        <h2 className="text-base font-semibold text-white">Account</h2>
        <Card variant="outlined" padding="md">
          <div className="space-y-3">
            <div className="flex justify-between items-center py-2 border-b border-gray-800">
              <span className="text-gray-500">Status</span>
              <strong className="text-white">{accountEmail || 'Guest (no account)'}</strong>
            </div>
            <p className="text-sm text-gray-500">
              An account is optional and is not required for file sharing. It will be used for future premium features.
            </p>
            <Button variant="primary" onClick={onOpenAccount} className="w-full justify-center">
              {accountEmail ? 'Manage account' : 'Sign in / Register'}
            </Button>
          </div>
        </Card>
      </section>
    </div>
  )
}