import { Device } from '@/domain/entities'
import { Button } from '@/presentation/components/common'

interface RecipientChipsProps {
  devices: Device[]
  selectedDevices: string[]
  onToggle: (id: string) => void
}

export function RecipientChips({ devices, selectedDevices, onToggle }: RecipientChipsProps) {
  return (
    <div className="flex flex-wrap gap-2">
      {devices.map((device) => (
        <Button
          key={device.id}
          variant={selectedDevices.includes(device.id) ? 'primary' : 'ghost'}
          size="sm"
          className="h-10"
          onClick={() => onToggle(device.id)}
        >
          {device.paired && '🔒 '}{device.name}
        </Button>
      ))}
    </div>
  )
}