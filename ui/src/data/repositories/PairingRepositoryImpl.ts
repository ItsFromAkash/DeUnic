import type { PairingRepository, IncomingOfferRepository } from '@/domain/repositories'
import { PairingRequest, IncomingOffer } from '@/domain/entities'
import {
  requestNativePairing,
  respondNativePairing,
  listNativeIncoming,
  respondNativeIncoming,
} from '@/data/bridge/nativeBridge'

export class PairingRepositoryImpl implements PairingRepository {
  async requestPairing(deviceId: string): Promise<boolean> {
    return requestNativePairing(deviceId)
  }

  async respondPairing(incomingId: string, accept: boolean): Promise<void> {
    await respondNativePairing(incomingId, accept)
  }

  async listIncomingPairings(): Promise<PairingRequest[]> {
    // This would need to be implemented with a native call
    // For now return empty array - pairing requests come via events
    return []
  }
}

export class IncomingOfferRepositoryImpl implements IncomingOfferRepository {
  async listIncomingOffers(): Promise<IncomingOffer[]> {
    const offers = await listNativeIncoming()
    return offers.map(IncomingOffer.fromIncomingOfferInfo)
  }

  async respondIncoming(incomingId: string, accept: boolean): Promise<void> {
    await respondNativeIncoming(incomingId, accept)
  }
}