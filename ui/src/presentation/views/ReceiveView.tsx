import { useReceive } from '@/presentation/hooks'
import { ReceiveList } from '@/presentation/components/receive'
import { ContentArea } from '@/presentation/components/layout'

export function ReceiveView() {
  const {
    incomingOffers,
    pairingIncoming,
    respondOffer,
    respondPairing,
  } = useReceive()

  return (
    <ContentArea>
      <ReceiveList
        incomingOffers={incomingOffers}
        pairingIncoming={pairingIncoming}
        onAcceptOffer={(id) => respondOffer(id, true)}
        onRejectOffer={(id) => respondOffer(id, false)}
        onAcceptPairing={(id) => respondPairing(id, true)}
        onRejectPairing={(id) => respondPairing(id, false)}
      />
    </ContentArea>
  )
}