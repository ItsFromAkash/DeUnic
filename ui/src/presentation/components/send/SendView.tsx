import { Device } from '@/domain/entities'
import { PickedItemEntity } from '@/domain/entities'
import { SendPanel } from './SendPanel'
import { RecipientChips } from './RecipientChips'
import { Button, Icon } from '@/presentation/components/common'

interface SendViewProps {
  selectedItems: PickedItemEntity[]
  totalSelectedSize: number
  pickerBusy: boolean
  isDragging: boolean
  devices: Device[]
  selectedDevices: string[]
  onPickFiles: () => void
  onPickFolder: () => void
  onDrop: (event: React.DragEvent<HTMLDivElement>) => void
  onDragEnter: () => void
  onDragLeave: () => void
  onDragOver: (event: React.DragEvent<HTMLDivElement>) => void
  onRemoveItem: (index: number) => void
  onToggleDevice: (id: string) => void
  onSend: () => void
}

export function SendView({
  selectedItems,
  totalSelectedSize,
  pickerBusy,
  isDragging,
  devices,
  selectedDevices,
  onPickFiles,
  onPickFolder,
  onDrop,
  onDragEnter,
  onDragLeave,
  onDragOver,
  onRemoveItem,
  onToggleDevice,
  onSend,
}: SendViewProps) {
  return (
    <div>
      <div className="mb-6">
        <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">Send</span>
        <h1 className="text-3xl font-bold text-white mt-1">Select and send</h1>
      </div>

      <SendPanel
        selectedItems={selectedItems}
        totalSelectedSize={totalSelectedSize}
        pickerBusy={pickerBusy}
        isDragging={isDragging}
        onPickFiles={onPickFiles}
        onPickFolder={onPickFolder}
        onDrop={onDrop}
        onDragEnter={onDragEnter}
        onDragLeave={onDragLeave}
        onDragOver={onDragOver}
        onRemoveItem={onRemoveItem}
      />

      <div className="mt-8">
        <div className="flex justify-between items-center mb-3">
          <strong>Recipients</strong>
          <span className="text-sm text-gray-500">{selectedDevices.length} selected</span>
        </div>
        <RecipientChips devices={devices} selectedDevices={selectedDevices} onToggle={onToggleDevice} />
      </div>

      <Button
        variant="primary"
        className="w-full mt-6"
        size="lg"
        leftIcon={<Icon name="Send" size={17} />}
        onClick={onSend}
        disabled={!selectedItems.length || !selectedDevices.length}
      >
        Send
      </Button>
    </div>
  )
}