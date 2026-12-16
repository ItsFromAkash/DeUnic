import { GalleryFile } from '@/domain/entities'
import { GalleryCard } from './GalleryCard'
import { Button, Icon } from '@/presentation/components/common'

interface GalleryListProps {
  galleryFiles: GalleryFile[]
  filteredGalleryFiles: GalleryFile[]
  galleryLoading: boolean
  galleryError: string
  galleryCategoryFilter: string
  galleryCounts: Record<string, number>
  gallerySelected: string[]
  savingGallery: boolean
  deletingGallery: boolean
  onCategoryChange: (filter: string) => void
  onToggleSelect: (path: string) => void
  onOpenPreview: (file: GalleryFile) => void
  onSaveSelected: (paths: string[]) => void
  onDeleteSelected: (paths: string[]) => void
  onClearSelection: () => void
  onRefresh: () => void
}

const CATEGORIES = [
  { id: 'all', label: 'All' },
  { id: 'image', label: 'Images' },
  { id: 'video', label: 'Videos' },
  { id: 'document', label: 'Documents' },
  { id: 'other', label: 'Other' },
] as const

export function GalleryList({
  galleryFiles,
  filteredGalleryFiles,
  galleryLoading,
  galleryError,
  galleryCategoryFilter,
  galleryCounts,
  gallerySelected,
  savingGallery,
  deletingGallery,
  onCategoryChange,
  onToggleSelect,
  onOpenPreview,
  onSaveSelected,
  onDeleteSelected,
  onClearSelection,
  onRefresh,
}: GalleryListProps) {
  return (
    <div>
      <div className="flex items-center justify-between gap-4 mb-6">
        <div>
          <span className="text-xs font-semibold text-gray-500 uppercase tracking-wider">Gallery</span>
          <h1 className="text-3xl font-bold text-white mt-1">Downloaded files</h1>
        </div>
        <Button variant="secondary" size="sm" leftIcon={<Icon name="RefreshCw" size={14} />} onClick={onRefresh} disabled={galleryLoading}>
          {galleryLoading ? 'Loading…' : 'Refresh'}
        </Button>
      </div>

      <div className="flex flex-wrap gap-2 mb-6" aria-label="Filter by category">
        {CATEGORIES.map((category) => (
          <button
            key={category.id}
            onClick={() => onCategoryChange(category.id)}
            className={`
              inline-flex items-center gap-2 px-4 py-1.5 rounded-full border transition-all
              ${galleryCategoryFilter === category.id
                ? 'bg-white text-black border-transparent'
                : 'bg-gray-800/50 text-gray-400 border-gray-700 hover:bg-gray-800 hover:text-white'}
            `}
            type="button"
          >
            {category.label} <span className="font-semibold">{galleryCounts[category.id] || 0}</span>
          </button>
        ))}
      </div>

      {gallerySelected.length > 0 && (
        <div className="flex flex-wrap items-center gap-3 p-3 mb-6 bg-gray-800/50 border border-gray-700 rounded-xl">
          <span className="text-sm text-gray-300">{gallerySelected.length} selected</span>
          <Button
            variant="primary"
            size="sm"
            leftIcon={<Icon name="Save" size={14} />}
            onClick={() => onSaveSelected(gallerySelected)}
            disabled={savingGallery}
          >
            {savingGallery ? 'Saving…' : 'Save to device'}
          </Button>
          <Button
            variant="ghost"
            size="sm"
            leftIcon={<Icon name="Trash2" size={14} />}
            onClick={() => onDeleteSelected(gallerySelected)}
            disabled={deletingGallery}
            className="text-red-400 hover:text-red-300"
          >
            Remove
          </Button>
          <Button variant="ghost" size="sm" onClick={onClearSelection}>
            Clear
          </Button>
        </div>
      )}

      {galleryError && (
        <div className="flex flex-col items-center justify-center py-12 px-4 text-center bg-gray-900/30 border border-gray-800 rounded-2xl mb-6">
          <p className="text-gray-500 mb-3">{galleryError}</p>
          <Button variant="secondary" size="sm" leftIcon={<Icon name="RefreshCw" size={14} />} onClick={onRefresh}>
            Retry
          </Button>
        </div>
      )}

      {!galleryError && galleryFiles.length === 0 && !galleryLoading && (
        <div className="flex flex-col items-center justify-center py-12 px-4 text-center bg-gray-900/30 border border-dashed border-gray-800 rounded-2xl mb-6">
          <Icon name="Folder" size={28} className="text-gray-500 mb-3" />
          <strong className="text-white block mb-1">No downloaded files yet</strong>
          <p className="text-gray-500 max-w-md">
            Files you receive appear here. You can preview them and save copies to this device.
          </p>
        </div>
      )}

      {!galleryError && galleryFiles.length > 0 && filteredGalleryFiles.length === 0 && (
        <div className="flex flex-col items-center justify-center py-12 px-4 text-center bg-gray-900/30 border border-gray-800 rounded-2xl mb-6">
          <p className="text-gray-500">No files in this category.</p>
        </div>
      )}

      <div className="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-4 xl:grid-cols-5 gap-4">
        {filteredGalleryFiles.map((file) => (
          <GalleryCard
            key={file.path}
            file={file}
            selected={gallerySelected.includes(file.path)}
            onOpen={onOpenPreview}
            onToggle={onToggleSelect}
          />
        ))}
      </div>
    </div>
  )
}