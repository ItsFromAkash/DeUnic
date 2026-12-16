import { useGallery } from '@/presentation/hooks'
import { GalleryList, GalleryPreview } from '@/presentation/components/gallery'
import { ConfirmDeleteDialog } from '@/presentation/components/common'
import { ContentArea } from '@/presentation/components/layout'

export function GalleryView() {
  const {
    galleryFiles,
    filteredGalleryFiles,
    galleryLoading,
    galleryError,
    galleryCategoryFilter,
    galleryCounts,
    gallerySelected,
    previewFile,
    previewText,
    previewTextLoading,
    previewSaveMessage,
    videoBlobUrl,
    savingGallery,
    deletingGallery,
    confirmingDelete,
    loadGallery,
    openPreview,
    closePreview,
    toggleSelected,
    saveSelected,
    deleteSelected,
    confirmDelete,
    cancelDelete,
    setCategoryFilter,
  } = useGallery()

  return (
    <>
      <ContentArea>
        <GalleryList
          galleryFiles={galleryFiles}
          filteredGalleryFiles={filteredGalleryFiles}
          galleryLoading={galleryLoading}
          galleryError={galleryError}
          galleryCategoryFilter={galleryCategoryFilter}
          galleryCounts={galleryCounts}
          gallerySelected={gallerySelected}
          savingGallery={savingGallery}
          deletingGallery={deletingGallery}
          onCategoryChange={setCategoryFilter}
          onToggleSelect={toggleSelected}
          onOpenPreview={openPreview}
          onSaveSelected={(paths) => saveSelected(paths, false)}
          onDeleteSelected={confirmDelete}
          onClearSelection={() => gallerySelected.length && gallerySelected.forEach(() => {})} // Will be handled by setGallerySelected
          onRefresh={loadGallery}
        />
      </ContentArea>
      {previewFile && (
        <GalleryPreview
          file={previewFile}
          previewText={previewText}
          previewTextLoading={previewTextLoading}
          previewSaveMessage={previewSaveMessage}
          videoBlobUrl={videoBlobUrl}
          savingGallery={savingGallery}
          deletingGallery={deletingGallery}
          onSave={(path) => saveSelected([path], true)}
          onDelete={(path) => confirmDelete([path])}
          onClose={closePreview}
        />
      )}
      {confirmingDelete && (
        <ConfirmDeleteDialog
          count={confirmingDelete.length}
          onConfirm={() => deleteSelected(confirmingDelete)}
          onCancel={cancelDelete}
          deleting={deletingGallery}
        />
      )}
    </>
  )
}