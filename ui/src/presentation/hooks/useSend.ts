import { useCallback } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { useFilePickerRepository, useTransferRepository } from '@/presentation/context/hooks'
import { PickedItemEntity } from '@/domain/entities'

export function useSend() {
  const { selectedItems, selectedDevices, pickerBusy, isDragging } = useAppState()
  const dispatch = useAppDispatch()
  const filePickerRepository = useFilePickerRepository()
  const transferRepository = useTransferRepository()

  const pickFiles = useCallback(async () => {
    if (pickerBusy) return
    dispatch({ type: 'SET_PICKER_BUSY', payload: true })
    dispatch({ type: 'SET_MESSAGE', payload: '' })
    try {
      const picked = await filePickerRepository.pickFiles()
      if (picked.length) {
        dispatch({ type: 'ADD_SELECTED_ITEMS', payload: picked })
      }
      dispatch({ type: 'SET_ACTIVE_VIEW', payload: 'send' })
    } catch (error) {
      dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to pick files' })
    } finally {
      dispatch({ type: 'SET_PICKER_BUSY', payload: false })
    }
  }, [pickerBusy, dispatch, filePickerRepository])

  const pickFolder = useCallback(async () => {
    if (pickerBusy) return
    dispatch({ type: 'SET_PICKER_BUSY', payload: true })
    dispatch({ type: 'SET_MESSAGE', payload: '' })
    try {
      const picked = await filePickerRepository.pickFolder()
      if (picked.length) {
        dispatch({ type: 'ADD_SELECTED_ITEMS', payload: picked })
      }
      dispatch({ type: 'SET_ACTIVE_VIEW', payload: 'send' })
    } catch (error) {
      dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to pick folder' })
    } finally {
      dispatch({ type: 'SET_PICKER_BUSY', payload: false })
    }
  }, [pickerBusy, dispatch, filePickerRepository])

  const handleDrop = useCallback(
    (event: React.DragEvent<HTMLDivElement>) => {
      event.preventDefault()
      dispatch({ type: 'SET_IS_DRAGGING', payload: false })
      const files = Array.from(event.dataTransfer.files) as Array<File & { path?: string }>
      const withPaths = files.filter((file) => typeof file.path === 'string' && file.path.length > 0)
      if (withPaths.length) {
        const items = withPaths.map((file) => ({
          path: file.path as string,
          name: file.name,
          size: file.size,
          kind: 'file' as const,
        }))
        dispatch({ type: 'ADD_SELECTED_ITEMS', payload: items })
        return
      }
      dispatch({ type: 'SET_MESSAGE', payload: "Drag and drop cannot provide file paths here. Use the 'Select files' button." })
    },
    [dispatch],
  )

  const removeItem = useCallback(
    (index: number) => {
      dispatch({ type: 'REMOVE_SELECTED_ITEM', payload: index })
    },
    [dispatch],
  )

  const sendSelected = useCallback(async () => {
    if (!selectedDevices.length || !selectedItems.length) {
      dispatch({ type: 'SET_MESSAGE', payload: 'Select at least one recipient and one file or folder.' })
      return
    }
    dispatch({ type: 'SET_MESSAGE', payload: '' })
    try {
      const ids = await transferRepository.sendFiles(
        selectedItems.map((item: PickedItemEntity) => item.path),
        selectedDevices,
      )
      if (!ids.length) {
        dispatch({ type: 'SET_MESSAGE', payload: 'Could not start sending.' })
        return
      }
      dispatch({ type: 'CLEAR_SELECTED_ITEMS' })
      dispatch({ type: 'SET_ACTIVE_VIEW', payload: 'transfers' })
      // Refresh will be triggered by events
    } catch (error) {
      dispatch({ type: 'SET_MESSAGE', payload: error instanceof Error ? error.message : 'Failed to send' })
    }
  }, [dispatch, transferRepository, selectedItems, selectedDevices])

  const toggleDevice = useCallback(
    (id: string) => {
      dispatch({ type: 'TOGGLE_DEVICE', payload: id })
    },
    [dispatch],
  )

  const totalSelectedSize = selectedItems.reduce((total: number, item: PickedItemEntity) => total + item.size, 0)

  return {
    selectedItems,
    selectedDevices,
    pickerBusy,
    isDragging,
    totalSelectedSize,
    pickFiles,
    pickFolder,
    handleDrop,
    removeItem,
    sendSelected,
    toggleDevice,
    setDragging: (value: boolean) => dispatch({ type: 'SET_IS_DRAGGING', payload: value }),
  }
}