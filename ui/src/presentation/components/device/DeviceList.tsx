import { Device } from '@/domain/entities'
import { DeviceCard } from './DeviceCard'
import { Button, Icon, Input } from '@/presentation/components/common'

interface DeviceListProps {
  devices: Device[]
  filteredDevices: Device[]
  selectedDevices: string[]
  focusedDeviceId: string
  search: string
  onSearchChange: (value: string) => void
  onSelect: (device: Device) => void
  onPair: (device: Device) => void
  onUnpair: (device: Device) => void
  onRefresh: () => void
}

export function DeviceList({
  filteredDevices,
  selectedDevices,
  focusedDeviceId,
  search,
  onSearchChange,
  onSelect,
  onPair,
  onUnpair,
  onRefresh,
}: DeviceListProps) {
  return (
    <div>
      <div className="flex items-center justify-between gap-4 mb-6">
        <div>
          <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">LAN network</span>
          <h1 className="text-3xl font-bold text-white mt-1">Nearby devices</h1>
        </div>
        <Button variant="ghost" size="sm" leftIcon={<Icon name="RefreshCw" size={17} />} onClick={onRefresh} aria-label="Refresh">
          Refresh
        </Button>
      </div>

      <Input
        value={search}
        onChange={(e) => onSearchChange(e.target.value)}
        placeholder="Search by device name"
        leftIcon={<Icon name="Search" size={17} />}
        className="mb-4"
      />

      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-3">
        {filteredDevices.map((device) => (
          <DeviceCard
            key={device.id}
            device={device}
            focused={device.id === focusedDeviceId}
            selected={selectedDevices.includes(device.id)}
            onSelect={onSelect}
            onPair={onPair}
            onUnpair={onUnpair}
          />
        ))}
        {!filteredDevices.length && (
          <div className="col-span-full flex flex-col items-center justify-center py-12 px-4 text-center border border-dashed border-gray-800 rounded-2xl bg-gray-900/30">
            <span className="flex items-center justify-center w-12 h-12 rounded-full bg-gray-800 text-gray-400 mb-3">
              <Icon name="Wifi" size={23} />
            </span>
            <h2 className="text-lg font-semibold text-white mb-1">No nearby devices</h2>
            <p className="text-gray-500 max-w-md">
              Open DeUnic on another device on the same local network. It will appear here automatically.
            </p>
          </div>
        )}
      </div>

      <p className="mt-4 text-sm text-gray-500">
        Select a device to view its details. Any nearby device can send to you — nothing downloads until you accept the request on the Receive page.
      </p>
    </div>
  )
}