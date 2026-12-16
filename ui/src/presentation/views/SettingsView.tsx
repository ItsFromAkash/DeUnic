import { useSettings } from '@/presentation/hooks'
import { SettingsView as SettingsViewComponent } from '@/presentation/components/settings'
import { ContentArea } from '@/presentation/components/layout'

export function SettingsView() {
  const {
    deviceInfo,
    isAndroid,
    receiveDirBusy,
    accountEmail,
    pairedDevices,
    chooseReceiveFolder,
  } = useSettings()

  // We need to get the unpair function from context
  // For now, we'll pass a placeholder
  return (
    <ContentArea>
      <SettingsViewComponent
        deviceInfo={deviceInfo}
        isAndroid={isAndroid}
        receiveDirBusy={receiveDirBusy}
        accountEmail={accountEmail}
        pairedDevices={pairedDevices}
        onChooseReceiveFolder={chooseReceiveFolder}
        onUnpairDevice={() => {}} // Will be connected via context
        onOpenAccount={() => {}} // Will be connected via context
      />
    </ContentArea>
  )
}