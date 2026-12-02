// trator.cpp — o trator da demo: anda num talhão e anuncia na rede onde está.
//
// BASE: examples/nmea2000/nmea2000_generator/main.cpp da AgIsoStack++
//       https://github.com/Open-Agriculture/AgIsoStack-plus-plus
//       Licença MIT, (c) The Open-Agriculture Developers. Veja CREDITOS.md.
//
// Do exemplo vêm: a abertura do driver CAN (CanParametersParser + CANDriverFactory),
// o address claim com prazo, e o NMEA2000MessageInterface com cada mensagem ligada
// uma a uma (set_enable_sending_*_cyclically). O que muda em relação ao exemplo:
//   - a posição não é fixa: o trator percorre um talhão em passadas de ida e volta;
//   - além do NMEA 2000, manda a velocidade de solo ISOBUS (PGN 0xFE49, ISO 11783-7),
//     que a plantadeira do seeder_example precisa para dosar.
//
//   ./build/trator --interface vcan0 [--kmh 8]        (Ctrl+C para parar)
#include "can_arguments_parser.hpp"
#include "create_can_driver.hpp"
#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/nmea2000_message_definitions.hpp"
#include "isobus/isobus/nmea2000_message_interface.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <thread>

static std::atomic_bool running = { true };

void signal_handler(int)
{
	running = false;
}

namespace
{
	// O talhão: um retângulo de 60 x 120 m. Coordenadas locais em metros: leste (e) e norte (n).
	constexpr double LAT0 = -11.8640, LON0 = -55.5050; // origem do talhão (Sinop, MT)
	constexpr double LARGURA_TALHAO = 60, COMPRIMENTO_TALHAO = 120;
	// A barra da plantadeira tem 9,144 m. Passadas a 7,6 m deixam 1,5 m de sobreposição
	// na volta: é ali que o controle de seções (TC-SEC) tem que cortar.
	constexpr double PASSADA = 7.6;
	constexpr double INICIO_E = 4.6; // a barra começa inteira dentro do talhão
	constexpr double PI = 3.14159265358979323846;
	// Projeção equirretangular local (boa para poucos km): 1° de latitude ~ 111,32 km
	constexpr double METROS_POR_GRAU = 111320;

	struct Pose
	{
		double e, n, rumo; // rumo em radianos: 0 = norte, sentido horário
	};

	// Percurso "boustrophedon" (ida e volta, como um arado): retas norte-sul ligadas
	// por meias-voltas em semicírculo de raio PASSADA/2, por fora do talhão.
	class Percurso
	{
	public:
		Pose andar(double metros)
		{
			if (naCabeceira)
				return virar(metros);
			n += sentido * metros;
			const bool chegou = sentido > 0 ? n >= COMPRIMENTO_TALHAO : n <= 0;
			if (chegou)
			{
				n = sentido > 0 ? COMPRIMENTO_TALHAO : 0;
				if (e + PASSADA > LARGURA_TALHAO)
				{
					e = INICIO_E; // fim do talhão: recomeça (a cabine lembra o que já plantou)
					n = 0;
					sentido = 1;
				}
				else
				{
					naCabeceira = true;
					angulo = 0;
					centroE = e + PASSADA / 2;
				}
			}
			return { e, n, sentido > 0 ? 0 : PI };
		}

	private:
		Pose virar(double metros)
		{
			angulo += metros / (PASSADA / 2);
			if (angulo >= PI)
			{
				naCabeceira = false;
				sentido = -sentido;
				e = centroE + PASSADA / 2;
				return { e, n, sentido > 0 ? 0 : PI };
			}
			const double raio = PASSADA / 2;
			const double cabeceira = sentido > 0 ? COMPRIMENTO_TALHAO : 0;
			const double pe = centroE - std::cos(angulo) * raio;
			const double pn = cabeceira + sentido * std::sin(angulo) * raio;
			// subindo, vira pela direita (0 -> 180°); descendo, pela esquerda (180° -> 0)
			return { pe, pn, sentido > 0 ? angulo : PI - angulo };
		}

		double e = INICIO_E, n = 0;
		int sentido = 1; // 1 = para o norte
		bool naCabeceira = false;
		double angulo = 0, centroE = 0;
	};

	double argumento(int argc, char **argv, const char *nome, double padrao)
	{
		for (int i = 1; i + 1 < argc; i++)
			if (std::strcmp(argv[i], nome) == 0)
				return std::atof(argv[i + 1]);
		return padrao;
	}
} // namespace

int main(int argc, char **argv)
{
	std::signal(SIGINT, signal_handler);
	std::signal(SIGTERM, signal_handler);
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	const auto canParameters = CanParametersParser(argc, argv).parameters();
	const double kmh = argumento(argc, argv, "--kmh", 8.0);
	const double mps = kmh / 3.6;

	auto canDriver = CANDriverFactory::create(canParameters.interface, canParameters.driver);
	if (nullptr == canDriver)
	{
		return -1;
	}

	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);

	if ((!isobus::CANHardwareInterface::start()) || (!canDriver->get_is_valid()))
	{
		std::printf("Não consegui abrir a interface CAN.\n");
		return -2;
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(250));

	// O NAME de um trator agrícola (o mesmo que o scripts/send_velocidade.sh anuncia)
	isobus::NAME nome(0);
	nome.set_arbitrary_address_capable(true);
	nome.set_industry_group(2); // agrícola
	nome.set_device_class(0);
	nome.set_function_code(134); // trator
	nome.set_identity_number(2030);
	nome.set_ecu_instance(0);
	nome.set_function_instance(0);
	nome.set_device_class_instance(0);
	nome.set_manufacturer_code(1407); // o código que os exemplos da AgIsoStack++ usam

	auto trator = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(nome, 0, 0x01);

	// Como no exemplo: só continua depois do address claim
	auto enderecoFuturo = std::async(std::launch::async, [&trator]() {
		while (!trator->get_address_valid())
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
	});
	if (enderecoFuturo.wait_for(std::chrono::seconds(5)) == std::future_status::timeout)
	{
		std::printf("O address claim falhou.\n");
		return -3;
	}
	std::printf("trator na rede como 0x%02X, %.1f km/h (Ctrl+C para parar)\n", trator->get_address(), kmh);

	// Como no exemplo: tudo desligado, depois liga mensagem a mensagem
	isobus::NMEA2000MessageInterface gps(trator, false, false, false, false, false, false, false);
	gps.initialize();
	gps.set_enable_sending_position_rapid_update_cyclically(true); // 129025
	gps.set_enable_sending_gnss_position_data_cyclically(true); // 129029
	gps.set_enable_sending_cog_sog_cyclically(true); // 129026
	gps.set_enable_sending_vessel_heading_cyclically(true); // 127250

	auto &rapida = gps.get_position_rapid_update_transmit_message();
	auto &completa = gps.get_gnss_position_data_transmit_message();
	completa.set_gnss_method(isobus::NMEA2000Messages::GNSSPositionData::GNSSMethod::RTKFixedInteger);
	completa.set_number_of_space_vehicles(14);
	auto &cogSog = gps.get_cog_sog_transmit_message();
	cogSog.set_course_over_ground_reference(isobus::NMEA2000Messages::CourseOverGroundSpeedOverGroundRapidUpdate::CourseOverGroundReference::True);
	auto &proa = gps.get_vessel_heading_transmit_message();

	Percurso percurso;
	double distancia_mm = 0;
	auto proximo = std::chrono::steady_clock::now();
	int ciclo = 0;
	while (running)
	{
		const Pose p = percurso.andar(mps * 0.1);
		const double lat = LAT0 + p.n / METROS_POR_GRAU;
		const double lon = LON0 + p.e / (METROS_POR_GRAU * std::cos(LAT0 * PI / 180));
		const auto rumo = static_cast<std::uint16_t>(std::lround(p.rumo / 0.0001)); // resolução 1e-4 rad

		// as resoluções são as do exemplo: 1e-7 grau na rápida, 1e-16 grau na completa
		rapida.set_latitude(static_cast<std::int32_t>(std::lround(lat / 1e-7)));
		rapida.set_longitude(static_cast<std::int32_t>(std::lround(lon / 1e-7)));
		completa.set_latitude(static_cast<std::int64_t>(lat / 1e-16));
		completa.set_longitude(static_cast<std::int64_t>(lon / 1e-16));
		cogSog.set_course_over_ground(rumo);
		cogSog.set_speed_over_ground(static_cast<std::uint16_t>(std::lround(mps / 0.01))); // 0,01 m/s
		proa.set_heading(rumo);
		gps.update();

		// PGN 0xFE49, Ground-based speed and distance (ISO 11783-7):
		// bytes 0-1 velocidade (mm/s), 2-5 distância (mm), 6 reservado, 7 sentido (01 = para frente)
		distancia_mm += mps * 100;
		const auto mms = static_cast<std::uint16_t>(std::lround(mps * 1000));
		const auto dist = static_cast<std::uint32_t>(distancia_mm);
		const std::uint8_t solo[8] = { static_cast<std::uint8_t>(mms), static_cast<std::uint8_t>(mms >> 8),
			                             static_cast<std::uint8_t>(dist), static_cast<std::uint8_t>(dist >> 8),
			                             static_cast<std::uint8_t>(dist >> 16), static_cast<std::uint8_t>(dist >> 24),
			                             0xFF, 0x01 };
		isobus::CANNetworkManager::CANNetwork.send_can_message(0xFE49, solo, sizeof(solo), trator);

		if (++ciclo % 50 == 0) // a cada 5 s
			std::printf("e=%.1f n=%.1f m  rumo %.0f°  lat %.7f lon %.7f\n", p.e, p.n, p.rumo * 180 / PI, lat, lon);

		proximo += std::chrono::milliseconds(100);
		std::this_thread::sleep_until(proximo);
	}

	isobus::CANHardwareInterface::stop();
	return 0;
}
