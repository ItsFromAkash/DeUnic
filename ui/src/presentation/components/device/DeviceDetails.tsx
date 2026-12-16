import { Device } from '@/domain/entities'
import { Button, Icon, Card } from '@/presentation/components/common'

interface DeviceDetailsProps {
  device: Device
  selected?: boolean
  onPair?: (device: Device) => void
  onUnpair?: (device: Device) => void
  onToggleRecipient?: (device: Device) => void
}

export function DeviceDetails({
  device,
  selected = false,
  onPair,
  onUnpair,
  onToggleRecipient,
}: DeviceDetailsProps) {
  const isMobile = /android|iphone|ipad|ios|phone/i.test(device.platform)
  const deviceTypeLabel = isMobile ? 'Mobile device' : 'Computer'
  const deviceIconName = isMobile ? 'Smartphone' : 'Laptop'

  return (
    <aside className="sticky top-0" aria-label="Device details">
      <Card variant="outlined" padding="md">
        <div className="flex items-start gap-3 mb-4">
          <span className="flex items-center justify-center flex-shrink-0 w-12 h-12 rounded-xl bg-gray-800 text-gray-400">
            <Icon name={deviceIconName} size={24} />
          </span>
          <div className="min-w-0 flex-1">
            <h2 className="text-lg font-semibold text-white truncate">{device.name}</h2>
            <small className="text-gray-500">{device.platform}</small>
          </div>
        </div>

        <dl className="space-y-3 text-sm">
          <div className="flex justify-between gap-4">
            <dt className="text-gray-500 flex-shrink-0">Type</dt>
            <dd className="text-white font-medium text-right truncate">{deviceTypeLabel}</dd>
          </div>
          <div className="flex justify-between gap-4">
            <dt className="text-gray-500 flex-shrink-0">Operating system</dt>
            <dd className="text-white font-medium text-right truncate">{device.platform}</dd>
          </div>
          <div className="flex justify-between gap-4">
            <dt className="text-gray-500 flex-shrink-0">Status</dt>
            <dd className="text-green-400 font-medium text-right">Online</dd>
          </div>
          <div className="flex justify-between gap-4">
            <dt className="text-gray-500 flex-shrink-0">Connection</dt>
            <dd className="text-white font-medium text-right truncate">
              {device.paired ? 'Trusted (paired)' : 'Not paired yet'}
            </dd>
          </div>
          <div className="flex justify-between gap-4">
            <dt className="text-gray-500 flex-shrink-0">Fingerprint</dt>
            <dd className="text-gray-300 font-mono text-xs text-right truncate max-w-[200px]">
              {device.fingerprint}
            </dd>
          </div>
        </dl>

        <div className="mt-4 space-y-2">
          {device.paired ? (
            <Button
              variant="ghost"
              className="w-full justify-center"
              leftIcon={<Icon name="Unlock" size={13} />}
              onClick={() => onUnpair?.(device)}
            >
              Unpair
            </Button>
          ) : (
            <Button
              variant="secondary"
              className="w-full justify-center"
              leftIcon={<Icon name="ShieldCheck" size={13} />}
              onClick={() => onPair?.(device)}
            >
              Pair
            </Button>
          )}
          <Button
            variant={selected ? 'primary' : 'ghost'}
            className="w-full justify-center"
            leftIcon={selected ? <Icon name="Check" size={14} /> : <Icon name="Plus" size={14} />}
            onClick={() => onToggleRecipient?.(device)}
          >
            {selected ? 'Selected as recipient' : 'Select as recipient'}
          </Button>
        </div>
      </Card>
    </aside>
  )
}