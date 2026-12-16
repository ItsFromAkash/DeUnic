import { PickedItemEntity } from '@/domain/entities'
import { Button, Icon } from '@/presentation/components/common'

interface SendPanelProps {
  selectedItems: PickedItemEntity[]
  totalSelectedSize: number
  pickerBusy: boolean
  isDragging: boolean
  onPickFiles: () => void
  onPickFolder: () => void
  onDrop: (event: React.DragEvent<HTMLDivElement>) => void
  onDragEnter: () => void
  onDragLeave: () => void
  onDragOver: (event: React.DragEvent<HTMLDivElement>) => void
  onRemoveItem: (index: number) => void
}

export function SendPanel({
  selectedItems,
  totalSelectedSize,
  pickerBusy,
  isDragging,
  onPickFiles,
  onPickFolder,
  onDrop,
  onDragEnter,
  onDragLeave,
  onDragOver,
  onRemoveItem,
}: SendPanelProps) {
  return (
    <>
      <div
        className={`
          grid place-items-center gap-2 min-h-[220px] p-6 rounded-2xl border-2 border-dashed transition-all duration-150
          ${isDragging ? 'border-white bg-gray-800/50' : 'border-gray-700 bg-gray-900/30'}
        `}
        onDragEnter={onDragEnter}
        onDragLeave={onDragLeave}
        onDragOver={onDragOver}
        onDrop={onDrop}
      >
        <span className="flex items-center justify-center w-13 h-13 rounded-xl bg-gray-800 text-gray-400">
          <Icon name="Upload" size={25} />
        </span>
        <h2 className="text-lg font-semibold text-white">Select files or folders</h2>
        <p className="text-gray-500">Choose with the native file dialog</p>
        <div className="flex flex-wrap justify-center gap-2 mt-2">
          <Button variant="primary" onClick={onPickFiles} disabled={pickerBusy}>
            Select files
          </Button>
          <Button variant="secondary" onClick={onPickFolder} disabled={pickerBusy}>
            Select folder
          </Button>
        </div>
      </div>

      {selectedItems.length > 0 && (
        <div className="mt-6 space-y-3">
          <div className="flex justify-between text-sm text-gray-500">
            <strong className="text-white">{selectedItems.length} item(s)</strong>
            <span>{formatBytes(totalSelectedSize)}</span>
          </div>
          {selectedItems.map((item, index) => (
            <div key={`${item.path}-${index}`} className="grid grid-cols-[38px_1fr_32px] items-center gap-3 p-3 border border-gray-800 rounded-xl bg-gray-900/50">
              <span className="flex items-center justify-center w-10 h-10 rounded-xl bg-gray-800 text-gray-400">
                <Icon name={item.kind === 'folder' ? 'Folder' : 'Laptop'} size={18} />
              </span>
              <span className="min-w-0">
                <strong className="block text-white truncate">{item.name}</strong>
                <small className="text-gray-500 block truncate">{formatBytes(item.size)} · {item.path}</small>
              </span>
              <button
                onClick={() => onRemoveItem(index)}
                className="flex items-center justify-center w-8 h-8 rounded-lg hover:bg-white/5 text-gray-500 transition-colors"
                type="button"
              >
                <Icon name="X" size={16} />
              </button>
            </div>
          ))}
        </div>
      )}
    </>
  )
}

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}