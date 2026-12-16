import { useSend } from '@/presentation/hooks'
import { useDevices } from '@/presentation/hooks'
import { SendView as SendViewComponent } from '@/presentation/components/send'

export function SendView() {
  const {
    selectedItems,
    totalSelectedSize,
    pickerBusy,
    isDragging,
    selectedDevices,
    pickFiles,
    pickFolder,
    handleDrop,
    removeItem,
    sendSelected,
    toggleDevice,
    setDragging,
  } = useSend()
  
  const { devices } = useDevices()

  return (
    <SendViewComponent
      selectedItems={selectedItems}
      totalSelectedSize={totalSelectedSize}
      pickerBusy={pickerBusy}
      isDragging={isDragging}
      devices={devices}
      selectedDevices={selectedDevices}
      onPickFiles={pickFiles}
      onPickFolder={pickFolder}
      onDrop={handleDrop}
      onDragEnter={() => setDragging(true)}
      onDragLeave={() => setDragging(false)}
      onDragOver={(e) => e.preventDefault()}
      onRemoveItem={removeItem}
      onToggleDevice={toggleDevice}
      onSend={sendSelected}
    />
  )
}