import { memo } from 'react'
import { Device } from '@/domain/entities'
import { Button, Icon } from '@/presentation/components/common'

interface DeviceCardProps {
  device: Device
  focused?: boolean
  selected?: boolean
  onSelect?: (device: Device) => void
  onPair?: (device: Device) => void
  onUnpair?: (device: Device) => void
}

export const DeviceCard = memo(function DeviceCard({
  device,
  focused = false,
  selected = false,
  onSelect,
  onPair,
  onUnpair,
}: DeviceCardProps) {
  const isMobile = /android|iphone|ipad|ios|phone/i.test(device.platform)
  const deviceIconName = isMobile ? 'Smartphone' : 'Laptop'

  return (
    <div
      className={`
        flex items-center gap-3 min-h-[76px] px-3 py-2 rounded-xl border transition-all duration-150
        ${selected
          ? 'border-white/55 shadow-[inset_0_0_0_1px_rgba(255,255,255,0.35)]'
          : focused
          ? 'border-white/20'
          : 'border-gray-800 hover:border-white/20'}
        ${selected ? 'bg-gray-800/50' : 'bg-gray-900/50'}
      `}
    >
      <button
        onClick={() => onSelect?.(device)}
        className="flex items-center gap-3 flex-1 min-w-0 p-1 rounded-lg hover:bg-white/5 transition-colors"
        aria-pressed={selected}
        type="button"
      >
        <span className="flex items-center justify-center flex-shrink-0 w-11 h-11 rounded-xl bg-gray-800 text-gray-400">
          <Icon name={deviceIconName} size={22} />
        </span>
        <span className="min-w-0 flex-1">
          <strong className="block text-white truncate">{device.name}</strong>
          <small className="text-gray-500 block truncate">
            {device.platform} · {device.paired ? 'Paired' : 'Not paired'}
          </small>
        </span>
        <span className="flex items-center justify-center flex-shrink-0 w-6 h-6 rounded-full bg-green-500/15 text-green-500" title="Available">
          <Icon name="Wifi" size={13} />
        </span>
      </button>
      <div className="flex items-center flex-shrink-0">
        {device.paired ? (
          <Button
            variant="ghost"
            size="sm"
            leftIcon={<Icon name="Unlock" size={13} />}
            onClick={() => onUnpair?.(device)}
          >
            Unpair
          </Button>
        ) : (
          <Button
            variant="secondary"
            size="sm"
            leftIcon={<Icon name="ShieldCheck" size={13} />}
            onClick={() => onPair?.(device)}
          >
            Pair
          </Button>
        )}
      </div>
    </div>
  )
})

DeviceCard.displayName = 'DeviceCard'