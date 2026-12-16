import { memo } from 'react'
import { GalleryFile } from '@/domain/entities'
import { Icon } from '@/presentation/components/common'

interface GalleryCardProps {
  file: GalleryFile
  selected: boolean
  onOpen: (file: GalleryFile) => void
  onToggle: (path: string) => void
}

export const GalleryCard = memo(function GalleryCard({
  file,
  selected,
  onOpen,
  onToggle,
}: GalleryCardProps) {
  const getCategoryIcon = (category: string) => {
    switch (category) {
      case 'image': return 'Images'
      case 'video': return 'Film'
      case 'document': return 'FileText'
      default: return 'File'
    }
  }

  return (
    <article
      className={`
        relative border rounded-xl overflow-hidden transition-all duration-150
        ${selected ? 'border-white ring-2 ring-white/20' : 'border-gray-800 hover:border-white/20'}
        ${selected ? 'bg-gray-800/50' : 'bg-gray-900/50'}
      `}
    >
      <button
        onClick={() => onOpen(file)}
        className="w-full aspect-[4/3] bg-gray-800 relative"
        type="button"
        aria-label={`Preview ${file.name}`}
      >
        {file.thumb ? (
          <img src={file.thumb} alt="" loading="lazy" className="w-full h-full object-cover" />
        ) : (
          <span className="flex items-center justify-center w-full h-full text-gray-500">
            <Icon name={getCategoryIcon(file.category)} size={26} />
          </span>
        )}
      </button>
      <button
        className={`
          absolute top-2 right-2 flex items-center justify-center w-7 h-7 rounded-full border transition-all
          ${selected
            ? 'bg-white text-black border-transparent'
            : 'bg-black/60 text-white border-gray-700 hover:bg-white/10'}
        `}
        onClick={() => onToggle(file.path)}
        type="button"
        aria-pressed={selected}
        aria-label={selected ? `Deselect ${file.name}` : `Select ${file.name}`}
      >
        {selected && <Icon name="Check" size={14} />}
      </button>
      <div className="p-3 min-w-0">
        <strong className="block text-white truncate" title={file.name}>
          {file.name}
        </strong>
        <small className="text-gray-500 block truncate">
          {formatBytes(file.size)}{file.modifiedMs ? ` · ${formatDate(file.modifiedMs)}` : ''}
        </small>
      </div>
    </article>
  )
})

GalleryCard.displayName = 'GalleryCard'

function formatBytes(bytes: number): string {
  if (!bytes || !Number.isFinite(bytes)) return '0 B'
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  const index = Math.min(Math.floor(Math.log(bytes) / Math.log(1024)), units.length - 1)
  return `${(bytes / 1024 ** index).toFixed(index ? 1 : 0)} ${units[index]}`
}

function formatDate(ms: number): string {
  if (!ms) return ''
  return new Date(ms).toLocaleDateString()
}