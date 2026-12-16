import { useCallback, useEffect, useMemo, useRef } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { useGalleryRepository } from '@/presentation/context/hooks'
import { GalleryFile } from '@/domain/entities'

export function useGallery() {
  const {
    galleryFiles,
    galleryLoading,
    galleryError,
    galleryCategoryFilter,
    gallerySelected,
    previewFile,
    previewText,
    previewTextLoading,
    previewSaveMessage,
    videoBlobUrl,
    savingGallery,
    deletingGallery,
    confirmingDelete,
  } = useAppState()
  const dispatch = useAppDispatch()
  const galleryRepository = useGalleryRepository()

  const loadGallery = useCallback(async () => {
    dispatch({ type: 'SET_GALLERY_LOADING', payload: true })
    try {
      const files = await galleryRepository.listFiles()
      dispatch({ type: 'SET_GALLERY_FILES', payload: files })
      dispatch({ type: 'SET_GALLERY_ERROR', payload: '' })
    } catch {
      dispatch({ type: 'SET_GALLERY_ERROR', payload: 'Could not load downloaded files.' })
    } finally {
      dispatch({ type: 'SET_GALLERY_LOADING', payload: false })
    }
  }, [galleryRepository, dispatch])

  const galleryCounts = useMemo(() => {
    const counts: Record<string, number> = {
      all: galleryFiles.length,
      image: 0,
      video: 0,
      document: 0,
      other: 0,
    }
    for (const file of galleryFiles) counts[file.category]++
    return counts
  }, [galleryFiles])

  const filteredGalleryFiles = useMemo(
    () =>
      galleryCategoryFilter === 'all'
        ? galleryFiles
        : galleryFiles.filter((file) => file.category === galleryCategoryFilter),
    [galleryFiles, galleryCategoryFilter],
  )

  const previewRequestRef = useRef(0)

  // Video blob URL handling
  useEffect(() => {
    if (!previewFile || previewFile.category !== 'video' || previewFile.size > 64 * 1024 * 1024) {
      dispatch({ type: 'SET_VIDEO_BLOB_URL', payload: null })
      return
    }
    let cancelled = false
    let objectUrl = ''
    void (async () => {
      try {
        const response = await fetch(galleryRepository.getPreviewUrl(previewFile.path))
        if (!response.ok) throw new Error('load failed')
        const blob = await response.blob()
        if (cancelled) return
        objectUrl = URL.createObjectURL(blob)
        dispatch({ type: 'SET_VIDEO_BLOB_URL', payload: objectUrl })
      } catch {
        if (!cancelled) dispatch({ type: 'SET_VIDEO_BLOB_URL', payload: null })
      }
    })()
    return () => {
      cancelled = true
      if (objectUrl) URL.revokeObjectURL(objectUrl)
      dispatch({ type: 'SET_VIDEO_BLOB_URL', payload: null })
    }
  }, [previewFile, galleryRepository, dispatch])

  const openPreview = useCallback(
    (file: GalleryFile) => {
      const request = ++previewRequestRef.current
      dispatch({ type: 'SET_VIDEO_BLOB_URL', payload: null })
      dispatch({ type: 'SET_PREVIEW_FILE', payload: file })
      dispatch({ type: 'SET_PREVIEW_TEXT', payload: null })
      dispatch({ type: 'SET_PREVIEW_SAVE_MESSAGE', payload: '' })
      if (file.isTextLike) {
        dispatch({ type: 'SET_PREVIEW_TEXT_LOADING', payload: true })
        void (async () => {
          try {
            const result = await galleryRepository.readText(file.path)
            if (previewRequestRef.current === request) dispatch({ type: 'SET_PREVIEW_TEXT', payload: result })
          } catch {
            if (previewRequestRef.current === request) {
              dispatch({ type: 'SET_PREVIEW_TEXT', payload: { text: 'Could not load this file for preview.', truncated: false } })
            }
          } finally {
            if (previewRequestRef.current === request) dispatch({ type: 'SET_PREVIEW_TEXT_LOADING', payload: false })
          }
        })()
      }
    },
    [galleryRepository, dispatch],
  )

  const closePreview = useCallback(() => {
    previewRequestRef.current++
    dispatch({ type: 'CLOSE_GALLERY_PREVIEW' })
  }, [dispatch])

  const toggleSelected = useCallback(
    (path: string) => {
      dispatch({ type: 'TOGGLE_GALLERY_SELECTED', payload: path })
    },
    [dispatch],
  )

  const saveSelected = useCallback(
    async (paths: string[], fromPreview: boolean) => {
      if (!paths.length || savingGallery) return
      dispatch({ type: 'SET_SAVING_GALLERY', payload: true })
      try {
        const results = await galleryRepository.saveFiles(paths)
        const saved = results.filter((r: { status: string }) => r.status === 'saved').length
        const exists = results.filter((r: { status: string }) => r.status === 'exists').length
        const failed = results.filter((r: { status: string }) => r.status === 'error')
        const parts: string[] = []
        if (saved > 0) parts.push(`Saved ${saved} to this device`)
        if (exists > 0) parts.push(`${exists} already on this device`)
        if (failed.length > 0) parts.push(`${failed.length} could not be saved: ${failed[0].message}`)
        const summary = parts.length ? `${parts.join(' · ')}.` : 'Nothing to save.'
        dispatch({ type: 'SET_MESSAGE', payload: summary })
        if (fromPreview) dispatch({ type: 'SET_PREVIEW_SAVE_MESSAGE', payload: summary })
        const done = new Set(results.filter((r: { status: string; path: string }) => r.status !== 'error').map((r: { path: string }) => r.path))
        if (done.size > 0) {
          dispatch({ type: 'SET_GALLERY_SELECTED', payload: gallerySelected.filter((p) => !done.has(p)) })
        }
      } catch {
        const summary = 'Could not save files to this device.'
        dispatch({ type: 'SET_MESSAGE', payload: summary })
        if (fromPreview) dispatch({ type: 'SET_PREVIEW_SAVE_MESSAGE', payload: summary })
      } finally {
        dispatch({ type: 'SET_SAVING_GALLERY', payload: false })
      }
    },
    [galleryRepository, dispatch, gallerySelected, savingGallery],
  )

  const deleteSelected = useCallback(
    async (paths: string[]) => {
      if (!paths.length || deletingGallery) return
      dispatch({ type: 'SET_DELETING_GALLERY', payload: true })
      try {
        const results = await galleryRepository.deleteFiles(paths)
        const deleted = results.filter((r: { success: boolean }) => r.success)
        const failed = results.filter((r: { success: boolean }) => !r.success)
        dispatch({
          type: 'SET_MESSAGE',
          payload: failed.length
            ? `Removed ${deleted.length} file(s); ${failed.length} could not be removed: ${failed[0].message}`
            : `Removed ${deleted.length} file(s) from DeUnic.`,
        })
        const removedPaths = new Set(deleted.map((r: { path: string }) => r.path))
        dispatch({ type: 'SET_GALLERY_SELECTED', payload: gallerySelected.filter((p) => !removedPaths.has(p)) })
        if (previewFile && removedPaths.has(previewFile.path)) closePreview()
        dispatch({ type: 'SET_CONFIRMING_DELETE', payload: null })
        await loadGallery()
      } catch {
        dispatch({ type: 'SET_MESSAGE', payload: 'Could not remove the selected downloads.' })
      } finally {
        dispatch({ type: 'SET_DELETING_GALLERY', payload: false })
      }
    },
    [galleryRepository, dispatch, gallerySelected, deletingGallery, previewFile, closePreview, loadGallery],
  )

  const confirmDelete = useCallback(
    (paths: string[]) => {
      dispatch({ type: 'SET_CONFIRMING_DELETE', payload: paths })
    },
    [dispatch],
  )

  const cancelDelete = useCallback(() => {
    dispatch({ type: 'SET_CONFIRMING_DELETE', payload: null })
  }, [dispatch])

  const setCategoryFilter = useCallback(
    (filter: string) => {
      dispatch({ type: 'SET_GALLERY_CATEGORY_FILTER', payload: filter as 'all' | 'image' | 'video' | 'document' | 'other' })
    },
    [dispatch],
  )

  return {
    galleryFiles,
    galleryLoading,
    galleryError,
    galleryCategoryFilter,
    gallerySelected,
    previewFile,
    previewText,
    previewTextLoading,
    previewSaveMessage,
    videoBlobUrl,
    savingGallery,
    deletingGallery,
    confirmingDelete,
    galleryCounts,
    filteredGalleryFiles,
    loadGallery,
    openPreview,
    closePreview,
    toggleSelected,
    saveSelected,
    deleteSelected,
    confirmDelete,
    cancelDelete,
    setCategoryFilter,
  }
}