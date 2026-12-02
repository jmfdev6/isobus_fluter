// tc.cpp — o Task Controller da cabine: recebe o DDOP e acompanha os valores
//
// BASE: examples/task_controller_server/main.cpp da AgIsoStack++
//       https://github.com/Open-Agriculture/AgIsoStack-plus-plus
//       Licença MIT, (c) The Open-Agriculture Developers. Veja CREDITOS.md.
//
// O exemplo traz o "MyTCServer": uma subclasse de isobus::TaskControllerServer com
// todos os métodos da norma respondendo o mínimo ("You can use this as a starting
// point for your own TC server!"). Aqui seguimos a mesma classe, na mesma ordem,
// e preenchemos só três métodos:
//   - store_device_descriptor_object_pool: guarda o DDOP (pode chegar em partes);
//   - activate_object_pool: lê o DDOP com o DeviceDescriptorObjectPool da própria
//     AgIsoStack++ e anota cada (elemento, DDI) para assinar;
//   - on_value_command: recebe os valores do implemento e avisa o Dart.
// E dois métodos nossos: ciclo() (assina os valores e resume o que mudou) e definir()
// (manda um valor ao implemento: taxa, seções). O que cada DDI significa está no
// dicionário público da ISO 11783-11: https://www.isobus.net/isobus/dDEntity
#include "agiso.h"
#include "servicos.hpp"

#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"
#include "isobus/isobus/isobus_task_controller_server.hpp"
#include "isobus/utility/system_timing.hpp"

#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace isobus;
using namespace isobus::task_controller_object;
using Cliente = std::shared_ptr<ControlFunction>;
using Chave = std::pair<std::uint16_t, std::uint16_t>; // (elemento, DDI)

namespace ddi
{
	// ISO 11783-11 (isobus.net, Data Dictionary)
	constexpr std::uint16_t TAXA_ALVO = 11; // Setpoint Count Per Area Application Rate
	constexpr std::uint16_t NIVEL_DEPOSITO = 78; // Actual Count Content
	constexpr std::uint16_t SECOES_1_16 = 161; // Actual Condensed Work State (1-16)
} // namespace ddi

class MyTCServer : public TaskControllerServer
{
public:
	// Como no exemplo, mas: 1 barra, 16 seções, sem canais de controle por posição
	explicit MyTCServer(std::shared_ptr<InternalControlFunction> internalControlFunction) :
	  TaskControllerServer(internalControlFunction,
	                       1, // barras
	                       16, // seções
	                       0, // canais de controle por posição
	                       TaskControllerOptions()
	                         .with_documentation()
	                         .with_tc_geo_without_position_based_control()
	                         .with_implement_section_control())
	{
	}

	bool activate_object_pool(Cliente cliente, ObjectPoolActivationError &erro, ObjectPoolErrorCodes &erroPool, std::uint16_t &, std::uint16_t &) override
	{
		std::lock_guard<std::mutex> trava(mutex);
		DeviceDescriptorObjectPool pool;
		if (!pool.deserialize_binary_object_pool(ddop, cliente->get_NAME()))
		{
			erro = ObjectPoolActivationError::ThereAreErrorsInTheDDOP;
			return false;
		}
		assinaturas.clear();
		nomes.clear();
		valores.clear();
		mudou.clear();
		for (std::uint16_t i = 0; i < pool.size(); i++)
		{
			auto objeto = pool.get_object_by_index(i);
			if (objeto->get_object_type() != ObjectTypes::DeviceElement)
				continue;
			// DET (elemento) -> DPD (dado de processo): a árvore da ISO 11783-10
			auto elemento = std::static_pointer_cast<DeviceElementObject>(objeto);
			std::printf("TC  | DET %u %s\n", elemento->get_element_number(), elemento->get_designator().c_str());
			for (std::uint16_t c = 0; c < elemento->get_number_child_objects(); c++)
			{
				auto filho = pool.get_object_by_id(elemento->get_child_object_id(c));
				if (!filho || (filho->get_object_type() != ObjectTypes::DeviceProcessData))
					continue;
				auto dado = std::static_pointer_cast<DeviceProcessDataObject>(filho);
				std::printf("TC  |     DPD  DDI %-3u %s\n", dado->get_ddi(), dado->get_designator().c_str());
				const Chave chave{ elemento->get_element_number(), dado->get_ddi() };
				assinaturas.push_back(chave);
				nomes[chave] = dado->get_designator();
			}
		}
		this->cliente = cliente;
		assinarNoProximoCiclo = true; // depois de a resposta da ativação sair
		erro = ObjectPoolActivationError::NoErrors;
		erroPool = ObjectPoolErrorCodes::NoErrors;
		return true;
	}

	bool change_designator(Cliente, std::uint16_t, const std::vector<std::uint8_t> &) override
	{
		return true;
	}

	bool deactivate_object_pool(Cliente) override
	{
		return true;
	}

	bool delete_device_descriptor_object_pool(Cliente, ObjectPoolDeletionErrors &) override
	{
		return true;
	}

	bool get_is_stored_device_descriptor_object_pool_by_structure_label(Cliente, const std::vector<std::uint8_t> &, const std::vector<std::uint8_t> &) override
	{
		return false; // nada guardado: o implemento sempre manda o DDOP inteiro
	}

	bool get_is_stored_device_descriptor_object_pool_by_localization_label(Cliente, const std::array<std::uint8_t, 7> &) override
	{
		return false;
	}

	bool get_is_enough_memory_available(std::uint32_t) override
	{
		return true;
	}

	void identify_task_controller(std::uint8_t) override
	{
	}

	void on_client_timeout(Cliente) override
	{
	}

	void on_process_data_acknowledge(Cliente, std::uint16_t, std::uint16_t, std::uint8_t, ProcessDataCommands) override
	{
	}

	void on_client_version_received(Cliente, std::uint8_t) override
	{
	}

	bool on_value_command(Cliente, std::uint16_t ddiRecebido, std::uint16_t elemento, std::int32_t valor, std::uint8_t &erros) override
	{
		std::lock_guard<std::mutex> trava(mutex);
		const Chave chave{ elemento, ddiRecebido };
		auto anterior = valores.find(chave);
		if ((anterior == valores.end()) || (anterior->second != valor))
			mudou.insert(chave);
		valores[chave] = valor;
		switch (ddiRecebido)
		{
			case ddi::TAXA_ALVO:
				avisar(AGISO_TAXA, valor);
				break;
			case ddi::SECOES_1_16:
				avisar(AGISO_SECOES, valor);
				break;
			case ddi::NIVEL_DEPOSITO:
				avisar(AGISO_DEPOSITO, valor);
				break;
			default:
				break;
		}
		erros = 0;
		return true;
	}

	bool store_device_descriptor_object_pool(Cliente cliente, const std::vector<std::uint8_t> &dados, bool anexar) override
	{
		std::lock_guard<std::mutex> trava(mutex);
		if (!anexar)
			ddop.clear();
		ddop.insert(ddop.end(), dados.begin(), dados.end());
		std::printf("TC  | DDOP recebido de 0x%02X: %zu bytes\n", cliente->get_address(), dados.size());
		return true;
	}

	// --- daqui para baixo, o que não está no exemplo ---

	// Chamado no lugar do server.update() do laço principal do exemplo
	void ciclo()
	{
		update();
		std::lock_guard<std::mutex> trava(mutex);
		if (assinarNoProximoCiclo && cliente)
		{
			assinarNoProximoCiclo = false;
			for (const auto &chave : assinaturas)
			{
				send_request_value(cliente, chave.second, chave.first); // "quanto vale agora?"
				send_change_threshold_measurement_command(cliente, chave.second, chave.first, 1); // "avise quando mudar"
			}
			std::printf("TC  | assinei %zu valores\n", assinaturas.size());
		}
		if (cliente && SystemTiming::time_expired_ms(ultimoResumo, 2000))
		{
			ultimoResumo = SystemTiming::get_timestamp_ms();
			for (const auto &chave : mudou)
				std::printf("TC  | %s (%u/%u) = %d\n", nomes[chave].c_str(), chave.first, chave.second, valores[chave]);
			mudou.clear();
		}
	}

	bool definir(std::uint16_t elemento, std::uint16_t ddiDestino, std::int32_t valor)
	{
		std::lock_guard<std::mutex> trava(mutex);
		return cliente && send_set_value(cliente, ddiDestino, elemento, static_cast<std::uint32_t>(valor));
	}

private:
	std::mutex mutex;
	std::vector<std::uint8_t> ddop;
	std::vector<Chave> assinaturas;
	std::map<Chave, std::int32_t> valores;
	std::map<Chave, std::string> nomes; // o designator que o implemento deu no DDOP
	std::set<Chave> mudou; // o que ainda não apareceu no resumo
	Cliente cliente;
	bool assinarNoProximoCiclo = false;
	std::uint32_t ultimoResumo = 0;
};

namespace
{
	std::shared_ptr<InternalControlFunction> ecuTC;
	std::unique_ptr<MyTCServer> server;
} // namespace

void tc_iniciar()
{
	// O NAME, como no exemplo ("Make sure you change these for your device")
	NAME nome(0);
	nome.set_arbitrary_address_capable(true);
	nome.set_industry_group(2);
	nome.set_device_class(0);
	nome.set_function_code(static_cast<std::uint8_t>(NAME::Function::TaskController));
	nome.set_identity_number(2028);
	nome.set_ecu_instance(0);
	nome.set_function_instance(0); // TC número 1
	nome.set_device_class_instance(0);
	nome.set_manufacturer_code(1407);
	ecuTC = CANNetworkManager::CANNetwork.create_internal_control_function(nome, 0, 0xF7);
	server.reset(new MyTCServer(ecuTC));
	// Como no exemplo, o idioma é definido antes do initialize(). Sem ele o TC não
	// responde ao pedido de idioma e o implemento espera 6 s a mais.
	auto &idioma = server->get_language_command_interface();
	idioma.set_language_code("pt");
	idioma.set_country_code("BR");
	server->initialize();
}

void tc_ciclo()
{
	if (server)
		server->ciclo();
}

void tc_parar()
{
	if (server)
		server->terminate();
	server.reset();
	if (ecuTC)
		CANNetworkManager::CANNetwork.deactivate_control_function(ecuTC);
	ecuTC.reset();
}

extern "C" int32_t agiso_tc_definir(uint16_t elemento, uint16_t ddiDestino, int32_t valor)
{
	return (server && server->definir(elemento, ddiDestino, valor)) ? 0 : -1;
}
