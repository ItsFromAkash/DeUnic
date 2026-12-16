import { useDeviceEvents } from '@/presentation/hooks'
import { useDevices } from '@/presentation/hooks'
import { DeviceList, DeviceDetails } from '@/presentation/components/device'
import { ContentArea } from '@/presentation/components/layout'

export function DevicesView() {
  const { refreshDevices } = useDeviceEvents()
  const {
    devices,
    filteredDevices,
    selectedDevices,
    focusedDeviceId,
    focusedDevice,
    search,
    setSearch,
    toggleDevice,
    selectDevice,
    pairDevice,
    unpairDevice,
  } = useDevices()

  return (
    <ContentArea>
      <div className="lg:grid lg:grid-cols-[1fr_318px] lg:gap-6 lg:items-start">
        <div className="min-w-0">
          <DeviceList
            devices={devices}
            filteredDevices={filteredDevices}
            selectedDevices={selectedDevices}
            focusedDeviceId={focusedDeviceId}
            search={search}
            onSearchChange={setSearch}
            onSelect={selectDevice}
            onPair={pairDevice}
            onUnpair={unpairDevice}
            onRefresh={refreshDevices}
          />
        </div>
        {focusedDevice && (
          <DeviceDetails
            device={focusedDevice}
            selected={selectedDevices.includes(focusedDevice.id)}
            onPair={pairDevice}
            onUnpair={unpairDevice}
            onToggleRecipient={(device) => toggleDevice(device.id)}
          />
        )}
      </div>
    </ContentArea>
  )
}