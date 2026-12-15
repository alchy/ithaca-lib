// @component ap_transport
// @purpose   Adapter portu Link v pameti: dvojice spojenych koncu pro testy celeho spojeni v procesu bez site.
// @depends   -
// @thread    any
//
// Dva konce jedne trubky; co jeden posle, druhy prijme v poradi. close(kod) na jednom konci da
// druhemu Closed (Peer, kod); zanik konce bez close() da druhemu Closed (Network) - jako spadle
// spojeni. Kazdy konec patri jednomu vlaknu (smeji to byt ruzna vlakna); wake() odkudkoli.
#pragma once

#include <ithaca/ap/transport/link.h>

#include <memory>
#include <utility>

namespace ithaca::ap::transport {

std::pair<std::unique_ptr<Link>, std::unique_ptr<Link>> createMemoryLinkPair();

}  // namespace ithaca::ap::transport
